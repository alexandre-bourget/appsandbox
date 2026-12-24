/* Build with the guest agent sources and flags, substituting this file for agent.c. Keep asserts enabled. */
#include <winsock2.h>
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <assert.h>
#include <stdio.h>
#include "p9copy.h"
#include "gl_vk_provision.h"
#include "../transport/asb_transport.h"

static DWORD clock_ms, stop_ms, late_fault_ms;
static unsigned disabled_mask, disable_count, recovery_reports;
static BOOL copy_done, recover_devices, second_adapter_late;
static BOOL disable_manually_after_recovery, manual_disable_observed;

static DWORD fake_wait(HANDLE handle, DWORD timeout)
{
    (void)handle;
    clock_ms += timeout;
    return clock_ms >= stop_ms ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}

static HDEVINFO fake_display_devices(const GUID *class_id, PCWSTR enumerator, HWND parent, DWORD flags)
{
    (void)class_id; (void)enumerator; (void)parent; (void)flags;
    return (HDEVINFO)1;
}

static BOOL fake_enum_device(HDEVINFO set, DWORD index, PSP_DEVINFO_DATA info)
{
    (void)set;
    if (index >= 2 || (index == 1 && second_adapter_late && clock_ms < late_fault_ms)) return FALSE;
    info->DevInst = index;
    return TRUE;
}

static BOOL fake_inf(HDEVINFO set, PSP_DEVINFO_DATA info, const DEVPROPKEY *key,
                     DEVPROPTYPE *type, BYTE *buffer, DWORD size, DWORD *required, DWORD flags)
{
    (void)set; (void)info; (void)key; (void)required; (void)flags;
    *type = DEVPROP_TYPE_STRING;
    return wcscpy_s((wchar_t *)buffer, size / sizeof(wchar_t), L"vrd.inf") == 0;
}

static BOOL fake_destroy_devices(HDEVINFO set) { (void)set; return TRUE; }

static CONFIGRET fake_status(ULONG *status, ULONG *problem, DEVINST device, ULONG flags)
{
    (void)flags;
    if (disabled_mask & (1u << device)) {
        *status = DN_HAS_PROBLEM;
        *problem = CM_PROB_DISABLED;
    } else if (disable_manually_after_recovery && clock_ms >= 57500) {
        *status = DN_HAS_PROBLEM;
        *problem = device == 0 ? CM_PROB_DISABLED : CM_PROB_FAILED_POST_START;
        if (device == 0) manual_disable_observed = TRUE;
    } else if (clock_ms >= late_fault_ms && !(recover_devices && disable_count == 2)) {
        *status = DN_HAS_PROBLEM;
        *problem = CM_PROB_FAILED_POST_START;
    } else {
        *status = DN_STARTED;
        *problem = 0;
    }
    return CR_SUCCESS;
}

static CONFIGRET fake_disable(DEVINST device, ULONG flags)
{
    (void)flags;
    assert(copy_done && clock_ms >= late_fault_ms);
    assert(!(disabled_mask & (1u << device)));
    disabled_mask |= 1u << device;
    disable_count++;
    return CR_SUCCESS;
}

static CONFIGRET fake_enable(DEVINST device, ULONG flags)
{
    (void)flags;
    assert(disabled_mask == 3 || (disabled_mask && disable_count == 2));
    disabled_mask &= ~(1u << device);
    return CR_SUCCESS;
}

static int discard_log(FILE **file, const char *path, const char *mode)
{
    (void)path; (void)mode;
    *file = NULL;
    return EACCES;
}

static int fake_share_copy(UINT32 port, const char *share, const wchar_t *path,
                           const char *filter, const P9CopyOptions *options, int *files)
{
    (void)port; (void)share; (void)path; (void)filter; (void)options;
    *files = 0;
    return P9_OK;
}

static int fake_send(AsbConn *connection, const void *buf, int length)
{
    (void)connection;
    if (length == sizeof("gpu_copy_done:0") - 1 && !memcmp(buf, "gpu_copy_done:0", length)) {
        assert(!copy_done && disable_count == 0);
        copy_done = TRUE;
    }
    if (length == sizeof("gpu_device_ok") - 1 && !memcmp(buf, "gpu_device_ok", length))
        recovery_reports++;
    return length;
}

static BOOL fake_no_gl(void) { return FALSE; }
static BOOL fake_runtime(const wchar_t *path) { (void)path; return TRUE; }

#define WaitForSingleObject fake_wait
#define SetupDiGetClassDevsW fake_display_devices
#define SetupDiEnumDeviceInfo fake_enum_device
#define SetupDiGetDevicePropertyW fake_inf
#define SetupDiDestroyDeviceInfoList fake_destroy_devices
#define CM_Get_DevNode_Status fake_status
#define CM_Disable_DevNode fake_disable
#define CM_Enable_DevNode fake_enable
#define fopen_s discard_log
#define p9_copy_share_ex fake_share_copy
#define asb_send fake_send
#define gpu_prefers_system_opengl fake_no_gl
#define nvidia_runtime_provision fake_runtime
#define main guest_agent_main
#include "agent.c"
#undef main

static void run_copy(DWORD stop_at, BOOL recovery_succeeds, BOOL second_late,
                     BOOL all_compatible_gpus, BOOL manual_disable,
                     unsigned expected_disables, unsigned expected_reports)
{
    GpuCopyState state = {0};
    clock_ms = disabled_mask = disable_count = recovery_reports = 0;
    stop_ms = stop_at;
    late_fault_ms = 45000;
    copy_done = FALSE;
    recover_devices = recovery_succeeds;
    second_adapter_late = second_late;
    disable_manually_after_recovery = manual_disable;
    manual_disable_observed = FALSE;
    state.all_compatible_gpus = all_compatible_gpus;
    state.copying = TRUE;
    state.count = 1;
    state.notify_sock = (AsbConn *)&state;
    strcpy_s(state.shares[0].share_name, sizeof(state.shares[0].share_name), "AppSandbox.Drv.0");
    strcpy_s(state.shares[0].dest_path, sizeof(state.shares[0].dest_path), "synthetic-driver-store");

    gpu_copy_thread(&state);

    assert(copy_done && !state.copying);
    assert(manual_disable_observed == manual_disable);
    assert(disable_count == expected_disables);
    assert(disabled_mask == 0 && recovery_reports == expected_reports);
}

int main(void)
{
    InitializeCriticalSection(&g_send_cs);
    run_copy(75000, TRUE, FALSE, TRUE, FALSE, 2, 1);  /* Late code 43 after an empty copy. */
    run_copy(75000, TRUE, TRUE, TRUE, FALSE, 2, 1);   /* Second adapter becomes visible after copy. */
    run_copy(75000, FALSE, FALSE, TRUE, FALSE, 2, 0); /* A persistent fault gets one attempt. */
    run_copy(44000, TRUE, FALSE, TRUE, FALSE, 0, 0);  /* No cycle after the worker stops. */
    run_copy(75000, TRUE, FALSE, FALSE, FALSE, 0, 0); /* Default mode never starts the pair watcher. */
    run_copy(75000, TRUE, FALSE, TRUE, TRUE, 2, 1);   /* Manual disable after recovery stays in effect. */
    DeleteCriticalSection(&g_send_cs);
    puts("6 GPU copy/recovery scenarios passed");
    return 0;
}

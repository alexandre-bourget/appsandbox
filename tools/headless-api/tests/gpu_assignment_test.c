#include <assert.h>
#include <wchar.h>
#include "../../../src/backend_win/gpu_assignment.h"

int main(void)
{
    const wchar_t *pair[] = {L"\\intel", L"\\nvidia"};
    const wchar_t *duplicate[] = {L"same", L"same"};
    const wchar_t *invalid[] = {L"ok", L"bad\npath"};
    wchar_t result[512];
    const wchar_t *quoted[] = {L"quote\"gpu", L"other"};

    assert(asb_gpu_assignment_list(pair, 2, result, 512));
    assert(wcsstr(result, L"\"AssignmentMode\":\"List\""));
    assert(wcsstr(result, L"\"AssignmentRequest\":{\"\\\\intel\":65535,\"\\\\nvidia\":65535}"));
    assert(asb_gpu_assignment_list(quoted, 2, result, 512));
    assert(wcsstr(result, L"quote\\\"gpu"));
    assert(asb_gpu_assignment_list(pair, 1, result, 512));
    assert(wcsstr(result, L"\"AssignmentMode\":\"List\""));
    assert(wcsstr(result, L"\"AssignmentRequest\":{\"\\\\intel\":65535}"));
    assert(!asb_gpu_assignment_list(pair, 0, result, 512));
    assert(!asb_gpu_assignment_list(pair, 2, result, 8));
    assert(!asb_gpu_assignment_list(duplicate, 2, result, 512));
    assert(!asb_gpu_assignment_list(invalid, 2, result, 512));
    return 0;
}

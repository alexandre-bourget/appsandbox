#ifndef ASB_GPU_ASSIGNMENT_H
#define ASB_GPU_ASSIGNMENT_H

#include <wchar.h>

/* Append without truncating; an incomplete HCS request must never be submitted. */
static inline int asb_gpu_assignment_append(wchar_t **p, size_t *left, const wchar_t *text)
{
    size_t n = wcslen(text);
    if (n >= *left) return 0;
    wmemcpy(*p, text, n + 1);
    *p += n;
    *left -= n;
    return 1;
}

static inline int asb_gpu_assignment_list(const wchar_t *const *ids, int count,
                                          wchar_t *out, size_t cap)
{
    wchar_t *p = out;
    size_t left = cap;
    int i, j;
    if (!out || !cap) return 0;
    out[0] = L'\0';
    if (!ids || count < 1) return 0;
    if (!asb_gpu_assignment_append(&p, &left,
            L"{\"ResourcePath\":\"VirtualMachine/ComputeTopology/Gpu\","
            L"\"RequestType\":\"Update\",\"Settings\":{\"AssignmentMode\":\"List\","
            L"\"AssignmentRequest\":{")) return 0;
    for (i = 0; i < count; ++i) {
        const wchar_t *s = ids[i];
        if (!s || !*s) return 0;
        for (j = 0; j < i; ++j)
            if (!wcscmp(s, ids[j])) return 0;
        if (!asb_gpu_assignment_append(&p, &left, i ? L",\"" : L"\"")) return 0;
        for (; *s; ++s) {
            if (*s < 0x20 || left < ((*s == L'\\' || *s == L'"') ? 3u : 2u)) return 0;
            if (*s == L'\\' || *s == L'"') { *p++ = L'\\'; --left; }
            *p++ = *s; --left;
        }
        *p = L'\0';
        if (!asb_gpu_assignment_append(&p, &left, L"\":65535")) return 0;
    }
    return asb_gpu_assignment_append(&p, &left, L"},\"AllowVendorExtension\":true}}");
}

#endif

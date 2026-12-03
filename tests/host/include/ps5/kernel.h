/* PC stand-in for the PS5 Payload SDK's <ps5/kernel.h> (tests/test_launcher.py) */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
extern const off_t KERNEL_OFFSET_PROC_P_VMSPACE, KERNEL_OFFSET_VMSPACE_VM_PMAP;
int kernel_proc_copyin(pid_t pid, const void *buf, intptr_t addr, size_t len);
int kernel_proc_copyout(pid_t pid, intptr_t addr, void *buf, size_t len);
int32_t kernel_copyin(const void *udaddr, intptr_t kaddr, size_t len);
int32_t kernel_copyout(intptr_t kaddr, void *udaddr, size_t len);
uint64_t kernel_getlong(intptr_t addr);
intptr_t kernel_get_proc(pid_t pid);
int kernel_get_vmem_protection(pid_t pid, intptr_t addr, size_t len);
int kernel_mprotect(pid_t pid, intptr_t addr, size_t size, int prot);

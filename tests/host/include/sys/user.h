/* PC stand-in for FreeBSD's <sys/user.h>: struct kinfo_proc, the fields the launcher reads */
#pragma once
#include <sys/types.h>
struct kinfo_proc { int ki_structsize; pid_t ki_pid; int ki_flag; char ki_stat; char ki_comm[20]; };

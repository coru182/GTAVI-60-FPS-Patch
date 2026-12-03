/* Forced first into source/auto/main.c for the PC test (tests/test_launcher.py): file paths under $HOST_ROOT,
 * the loader / VI-Patch ports from the environment, no real signals, faster sleeps. */
#pragma once
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <unistd.h>
#include <signal.h>
#include <stdbool.h>
FILE *host_fopen(const char *path, const char *mode);
int host_mkdir(const char *path, mode_t mode);
int host_stat(const char *path, struct stat *st);
int host_rename(const char *a, const char *b);
int host_unlink(const char *path);
int host_kill(pid_t pid, int sig);
unsigned host_sleep(unsigned s);
int host_connect(int s, const struct sockaddr *a, socklen_t n);
int host_bind(int s, const struct sockaddr *a, socklen_t n);
#define fopen host_fopen
#define mkdir host_mkdir
#define stat(p, b) host_stat(p, b)
#define rename host_rename
#define unlink host_unlink
#define kill host_kill
#define sleep host_sleep
#define connect host_connect
#define bind host_bind

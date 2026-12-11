/*
 * compat.c - minimal bare-metal POSIX fallbacks for FBNeo / libretro-common
 * on Circle-newlib (weak symbols so native newlib implementations win if
 * present).
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>

#include "../host.h"

__attribute__((weak))
int ftruncate(int fd, off_t length)
{
	(void)fd;
	(void)length;
	return 0;
}

__attribute__((weak))
int fsync(int fd)
{
	(void)fd;
	return 0;
}

__attribute__((weak))
int clock_gettime(clockid_t clk_id, struct timespec *tp)
{
	(void)clk_id;
	if (!tp) {
		errno = EINVAL;
		return -1;
	}
	double t = host_time();
	tp->tv_sec = (time_t)t;
	tp->tv_nsec = (long)((t - (double)tp->tv_sec) * 1000000000.0);
	return 0;
}

__attribute__((weak))
char *realpath(const char *path, char *resolved_path)
{
	if (!path)
		return NULL;
	if (!resolved_path) {
		size_t n = strlen(path) + 1;
		resolved_path = (char *)malloc(n);
		if (!resolved_path)
			return NULL;
		memcpy(resolved_path, path, n);
		return resolved_path;
	}
	strcpy(resolved_path, path);
	return resolved_path;
}

__attribute__((weak))
int access(const char *path, int mode)
{
	(void)mode;
	if (!path || !*path)
		return -1;
	FILE *f = fopen(path, "rb");
	if (f) {
		fclose(f);
		return 0;
	}
	return -1;
}

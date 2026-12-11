#include <stdint.h>
#include <stdio.h>
#include "streams/file_stream.h"

RFILE *rfopen(const char *path, const char *mode)
{
	return fopen(path, mode);
}

int rfclose(RFILE *stream)
{
	return stream ? fclose(stream) : 0;
}

int64_t rfseek(RFILE *stream, int64_t offset, int origin)
{
	if (!stream)
		return -1;
	return fseek(stream, (long)offset, origin) == 0 ? (int64_t)ftell(stream) : -1;
}

int rfgetc(RFILE *stream)
{
	return stream ? fgetc(stream) : EOF;
}

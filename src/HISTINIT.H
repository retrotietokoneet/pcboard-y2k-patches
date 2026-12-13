#ifndef HISTINIT_H
#define HISTINIT_H
/* 0 success, 1 create failed (including existing), 2 write/commit/close failed. */
int hist_create(const char *path);
#endif

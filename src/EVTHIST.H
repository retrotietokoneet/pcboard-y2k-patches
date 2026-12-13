#ifndef EVTHIST_H
#define EVTHIST_H
#include "PCBDSIO.H"
int evhist_read(const char *path,unsigned event,unsigned node,PCB_DATE32 *date);
int evhist_write(const char *path,unsigned event,unsigned node,PCB_DATE32 date);
int evhist_path(const char *src,char *dst,unsigned cap);
#endif

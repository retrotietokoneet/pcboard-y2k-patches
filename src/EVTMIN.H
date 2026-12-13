#ifndef EVTMIN_H
#define EVTMIN_H
#define EVM_OK 0
#define EVM_BAD 1
#define EVM_FAR 2
int evm_minutes(unsigned long today,unsigned long eventday,unsigned minute,unsigned *result);
int evm_suspend(unsigned eventminute,unsigned suspend,unsigned *result);
#endif

#include "EVTMIN.H"
/* Status fields are 16-bit; never silently wrap a day difference. */
int evm_minutes(unsigned long today,unsigned long eventday,unsigned minute,unsigned *result) {
 unsigned long delta, total;
 if(!result || !today || !eventday || minute>=1440U || eventday<today)return EVM_BAD;
 delta=eventday-today;
 if(delta>44UL)return EVM_FAR;
 total=delta*1440UL+(unsigned long)minute;
 if(total>65535UL)return EVM_FAR;
 *result=(unsigned)total;
 return EVM_OK;
}
int evm_suspend(unsigned eventminute,unsigned suspend,unsigned *result) {
 if(!result || eventminute>=65535U || suspend>=65535U)return EVM_BAD;
 /* Old display field is minute-of-day, including previous-day suspension. */
 *result=(unsigned)((eventminute+1440UL-(suspend%1440U))%1440UL);
 return EVM_OK;
}

#ifndef PCBDATE_H
#define PCBDATE_H
/* Independent, C89-compatible date core. Not yet wired into PCBoard. */
typedef unsigned long PCB_DATE32;
int pcb_date32_encode(unsigned year, unsigned month, unsigned day, PCB_DATE32 *out);
int pcb_date32_decode(PCB_DATE32 serial, unsigned *year, unsigned *month, unsigned *day);
int pcb_date32_parse(const char *text, PCB_DATE32 *out);
int pcb_date32_format(PCB_DATE32 serial, char *buffer, unsigned capacity);
int pcb_date32_user_serial(PCB_DATE32 serial, unsigned short *out);
#endif

#include "USRSTAMP.H"
#include <string.h>

#define DAY_OFFSET 4
#define MINUTE_OFFSET 8
#define PAIR_OFFSET 10
#define CHECKSUM_OFFSET (PAIR_OFFSET + PCB_STAMP_PAIR_SIZE)

static unsigned long read32(const unsigned char *bytes) {
  return (unsigned long)bytes[0] | ((unsigned long)bytes[1] << 8) |
         ((unsigned long)bytes[2] << 16) | ((unsigned long)bytes[3] << 24);
}

static void write32(unsigned char *bytes, unsigned long value) {
  unsigned i;
  for (i = 0; i < 4; ++i) {
    bytes[i] = (unsigned char)value;
    value >>= 8;
  }
}

static unsigned long checksum(const unsigned char *record, unsigned length) {
  unsigned long hash = 2166136261UL;
  unsigned i;
  for (i = 0; i < length; ++i)
    hash = ((hash ^ record[i]) * 16777619UL) & 0xffffffffUL;
  return hash;
}

static int extended_day(PCB_DATE32 day) {
  unsigned year, month, date;
  return pcb_date32_decode(day, &year, &month, &date) && year >= 2079;
}

int pcb_stamp_encode(PCB_DATE32 day, unsigned minute, const char *legacy,
                     unsigned char *record) {
  if (!legacy || !record || minute >= 1440 || !extended_day(day))
    return 0;
  memcpy(record, "ULO1", 4);
  write32(record + DAY_OFFSET, day);
  record[MINUTE_OFFSET] = (unsigned char)minute;
  record[MINUTE_OFFSET + 1] = (unsigned char)(minute >> 8);
  memcpy(record + PAIR_OFFSET, legacy, PCB_STAMP_PAIR_SIZE);
  write32(record + CHECKSUM_OFFSET, checksum(record, CHECKSUM_OFFSET));
  return 1;
}

int pcb_stamp_read(const unsigned char *record, unsigned size,
                   const char *legacy, PCB_DATE32 *day, unsigned *minute) {
  PCB_DATE32 stored_day;
  unsigned stored_minute;
  if (!record || size != PCB_STAMP_SIZE || !legacy || !day || !minute ||
      memcmp(record, "ULO1", 4) != 0 ||
      read32(record + CHECKSUM_OFFSET) != checksum(record, CHECKSUM_OFFSET))
    return PCB_STAMP_INVALID;
  stored_day = read32(record + DAY_OFFSET);
  stored_minute = record[MINUTE_OFFSET] |
                  ((unsigned)record[MINUTE_OFFSET + 1] << 8);
  if (!extended_day(stored_day) || stored_minute >= 1440)
    return PCB_STAMP_INVALID;
  if (memcmp(record + PAIR_OFFSET, legacy, PCB_STAMP_PAIR_SIZE) != 0)
    return PCB_STAMP_STALE;
  *day = stored_day;
  *minute = stored_minute;
  return PCB_STAMP_MATCH;
}

#define REDO_UID_OFFSET 4
#define REDO_STAMP_OFFSET 8
#define REDO_CHECKSUM_OFFSET (REDO_STAMP_OFFSET + PCB_STAMP_SIZE)

int pcb_stamp_prepare(unsigned long uid, PCB_DATE32 day, unsigned minute,
                      const char *legacy, unsigned char *journal) {
  if (!uid || uid > 0xffffffffUL || !journal ||
      !pcb_stamp_encode(day, minute, legacy, journal + REDO_STAMP_OFFSET))
    return 0;
  memcpy(journal, "ULJ1", 4);
  write32(journal + REDO_UID_OFFSET, uid);
  write32(journal + REDO_CHECKSUM_OFFSET, checksum(journal, REDO_CHECKSUM_OFFSET));
  return 1;
}

int pcb_stamp_journal_uid(const unsigned char *journal, unsigned size,
                          unsigned long *uid) {
  unsigned long value;
  if (!journal || size != PCB_STAMP_REDO_SIZE || !uid ||
      memcmp(journal, "ULJ1", 4) != 0 ||
      read32(journal + REDO_CHECKSUM_OFFSET) != checksum(journal, REDO_CHECKSUM_OFFSET))
    return 0;
  value = read32(journal + REDO_UID_OFFSET);
  if (!value)
    return 0;
  *uid = value;
  return 1;
}

int pcb_stamp_journal_time(const unsigned char *journal, unsigned size,
                           PCB_DATE32 *day, unsigned *minute) {
  unsigned long uid;
  const unsigned char *record;
  if (!pcb_stamp_journal_uid(journal, size, &uid))
    return 0;
  record = journal + REDO_STAMP_OFFSET;
  return pcb_stamp_read(record, PCB_STAMP_SIZE, (const char *)record + PAIR_OFFSET,
                        day, minute) == PCB_STAMP_MATCH;
}

int pcb_stamp_replay(const unsigned char *journal, unsigned size,
                     unsigned long current_uid, const char *legacy,
                     PCB_STAMP_STORE store, void *context) {
  unsigned long uid;
  PCB_DATE32 day;
  unsigned minute;
  int status;

  if (!legacy || !store || !pcb_stamp_journal_uid(journal, size, &uid))
    return PCB_STAMP_INVALID;
  status = pcb_stamp_read(journal + REDO_STAMP_OFFSET, PCB_STAMP_SIZE,
                          legacy, &day, &minute);
  if (status != PCB_STAMP_MATCH)
    return status;
  if (uid != current_uid)
    return PCB_STAMP_STALE;
  return store(context, uid, journal + REDO_STAMP_OFFSET) ?
         PCB_STAMP_MATCH : PCB_STAMP_REDO_IO;
}

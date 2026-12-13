#ifndef USRLIFE_H
#define USRLIFE_H

/* All participants must use the same DOS USERS directory. A successful
   acquire returns a DOS handle, which must be passed to release once. */
int pcb_user_lock(const char *users_path);
/* Retry denied record locks at 50 ms intervals, up to retries times. */
int pcb_user_lock_wait(const char *users_path, unsigned retries);
int pcb_user_unlock(int handle);

/* Node zero reserves the whole range for offline recovery. */
int pcb_user_lock_nodes(const char *users_path, unsigned node);
int pcb_user_unlock_nodes(int handle, unsigned node);

#endif

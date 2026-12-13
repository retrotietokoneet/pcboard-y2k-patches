#include "PCBLKIO.H"
/* A failed unlock must not be mistaken for a released lock. */
int pcb_lk_acquire(void *v) {
 PCB_LK_CTX *c=(PCB_LK_CTX *)v;
 if(!c || c->handle<0 || c->held || c->failed)return 0;
 if(!pcb_lock(c->handle,0UL,1UL))return 0;
 c->held=1;return 1;
}
int pcb_lk_release(void *v) {
 PCB_LK_CTX *c=(PCB_LK_CTX *)v;
 if(!c || !c->held)return 0;
 if(!pcb_unlock(c->handle,0UL,1UL)) {
  c->failed=1;return 0;
 }
 c->held=0;return 1;
}

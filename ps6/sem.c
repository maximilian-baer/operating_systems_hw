#include <signal.h>
#include <unistd.h>
#include "sem.h"
#include "spinlock.h"


extern int my_procnum; // defined by application, from 0...N_PROC-1

void sem_init(struct sem *s, int count) {
    s->lock = 0;
    s->count = count;
    for (int i = 0; i < N_PROC; i++) {
        s->waiting[i] = 0;
        s->pid[i] = 0;
        s->sleeps[i] = 0;
        s->wakes[i] = 0;
    }
}

int sem_try(struct sem *s){
    int ok = 0;
    spin_lock(&s->lock);
    // critical section
    if (s->count > 0) {
        s->count--;
        ok = 1;
    }
    spin_unlock(&s->lock);
    return ok;
}

void sem_wait (struct sem *s) {
    sigset_t usr1, oldmask, suspmask;
    
    sigemptyset(&usr1);
    // {SIGUSR1}
    sigaddset(&usr1, SIGUSR1);
    // block SIGUSR1 and save old mask
    sigprocmask(SIG_BLOCK, &usr1, &oldmask);
    suspmask = oldmask;
    // sleep mask lol
    sigdelset(&suspmask, SIGUSR1);
    while (1) {
        spin_lock(&s->lock);
        // critical section
        if (s->count > 0) {
            s->count--;
            spin_unlock(&s->lock);
            break;
        }
        s->pid[my_procnum] = getpid();
        s->waiting[my_procnum] = 1;
        s->sleeps[my_procnum]++;
        spin_unlock(&s->lock);

        // sleep + responsive to SIGUSR1
        sigsuspend(&suspmask);
    }
    // reset mask
    sigprocmask(SIG_SETMASK, &oldmask, NULL);
}

void sem_inc(struct sem *s) {
    pid_t to_wake[N_PROC];
    int n = 0;

    spin_lock(&s->lock);
    // critical section
    s->count++;
    for(int i = 0; i < N_PROC; i++) {
        if (s->waiting[i]) {
            s->waiting[i] = 0;
            s->wakes[i]++;
            to_wake[n] = s->pid[i];
            n++;
        }
    }
    spin_unlock(&s->lock);
    // notify sleaping processes
    for (int i = 0; i < n; i++) {
        kill(to_wake[i], SIGUSR1);
    }
}
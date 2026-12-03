#define SEM_H

#include <sys/types.h>

#define N_PROC 64

struct sem {
    volatile char lock; // spinlock protecting values below
    int count; // semaphore value
    int waiting[N_PROC]; // wait list
    pid_t pid[N_PROC]; // Unix pid of each waiting VCPU
    unsigned long sleeps[N_PROC];
    unsigned long wakes[N_PROC];    
};

void sem_init(struct sem *s, int count);
int sem_try(struct sem*s);
void sem_wait(struct sem *s);
void sem_inc(struct sem *s);


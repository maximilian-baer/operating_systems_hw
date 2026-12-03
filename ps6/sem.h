#ifndef SEM_H
#define SEM_H

#define N_PROC 64

struct sem {
    // spinlock protecting values below
    volatile char lock;
    // semaphore value
    int count; 
    // wait list bit map
    int waiting[N_PROC]; 
    // Unix pid of each waiting VCPU
    pid_t pid[N_PROC]; 
    // counters for problem 5
    unsigned long sleeps[N_PROC];
    unsigned long wakes[N_PROC];    
};

void sem_init(struct sem *s, int count);
int sem_try(struct sem*s);
void sem_wait(struct sem *s);
void sem_inc(struct sem *s);
#endif

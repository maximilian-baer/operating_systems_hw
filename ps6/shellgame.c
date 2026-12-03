#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "sem.h"

#define N_SHELLS 3
#define N_TASKS 6

int my_procnum;
static volatile sig_atomic_t handler_count = 0;

static const int from[N_TASKS] = {0, 0, 1, 1, 2, 2};
static const int to[N_TASKS] = {1, 2, 0, 2, 0, 1};

static void usr1_handler(int sig) {
    (void) sig;
    handler_count++;
}

static void child (struct sem * shells, int procnum, long moves) {
    my_procnum = procnum;
    fprintf(stderr, "VCPU %d starting, pid %d\n", my_procnum, getpid());

    for (long i = 0; i < moves; i++) {
        // waiting for pebble in from-shell to appear
        sem_wait(&shells[from[my_procnum]]);
        // shift it to to-shell
        sem_inc(&shells[to[my_procnum]]);
    }

    fprintf(stderr, "Child %d (pid %d) done, signal handler was invoked %d times\n", my_procnum, getpid(), (int) handler_count);
    fprintf(stderr, "VCPU %d done\n", my_procnum);
    exit(0);
}

int main(int argc, char *argv[]) {
    if(argc != 3) {
        fprintf(stderr, "Usage: %s <initial_pebbles> <moves_per_task>\n", argv[0]);
        return 1;
    }

    char *end;
    long init = strtol(argv[1], &end, 10);
    if(*end || init < 0) {
        fprintf(stderr, "Invalid initial count %s\n", argv[1]);
        return 1;
    }
    long moves = strtol(argv[2], &end, 10);
    if(*end || moves < 0) {
        fprintf(stderr, "Invalid number of moves: %s\n", argv[2]);
        return 1;
    }
    // set up shells as semaphores in shared memory region
    struct sem *shells = mmap(NULL, N_SHELLS * sizeof(struct sem), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if(shells == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    for(int i = 0; i < N_SHELLS; i++) {
        sem_init(&shells[i], (int) init);
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = usr1_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGUSR1, &sa, NULL) < 0) {
        perror("sigaction");
        return 1;
    }
    for (int i = 0; i < N_TASKS; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        }
        if(pid == 0) {
            child(shells, i, moves);
        }
    }
    fprintf(stderr, "Main process spawned all children, waiting...\n");
    int failed = 0, status;
    pid_t pid;
    for (int i = 0; i < N_TASKS; i++) {
        pid = wait(&status);
        if(pid < 0) {
            perror("wait");
            failed = 1;
            break;
        }
        if(WIFEXITED(status)) {
            fprintf(stderr, "Child pid %d exited w/ %d\n", pid, WEXITSTATUS(status));
            if(WEXITSTATUS(status) != 0) {
                failed = 1;
            }
        }else if (WIFSIGNALED(status) != 0) {
            fprintf(stderr, "Child pid %d killed by signal %d (%s) \n", pid, WTERMSIG(status), strsignal(WTERMSIG(status)));
            failed = 1;
        }
    }
    fprintf(stderr, "All children done!\n");
    printf("Sem#    val     Sleeps      Wakes\n");
    for (int s = 0; s < N_SHELLS; s++) {
        printf("%d     %d\n", s, shells[s].count);
        for (int p = 0; p < N_TASKS; p++) {
            printf("  VCPU %d %11lu %11lu\n", p, shells[s].sleeps[p], shells[s].wakes[p]);
        }
        if(shells[s].count != init) {
            failed = 1;
        }
    }

    if(failed) {
        printf("FAILURE: not all children exited cleanly or final values != %ld\n", init);
    }else {
        printf("SUCCESS: all children exited, all shells back to %ld\n", init);
    }

    munmap(shells, N_SHELLS * sizeof(struct sem));
    return failed;
}
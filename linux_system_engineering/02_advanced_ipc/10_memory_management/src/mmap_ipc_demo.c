/**
 * @file mmap_ipc_demo.c
 * @brief Demonstrates using mmap() with MAP_SHARED | MAP_ANONYMOUS to share
 *        memory between a parent and child. Successful child completion orders
 *        the parent's read; this is not a persistent-storage demonstration.
 */

#define _DEFAULT_SOURCE 1
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <string.h>

#define SHARED_MEM_SIZE 4096 /* Fixed example buffer, not a universal page size. */

int main(void) {
    int failed = 0;
    /* Retain wait ownership even if the invoking environment ignored SIGCHLD. */
    struct sigaction action = {0};
    action.sa_handler = SIG_DFL;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGCHLD, &action, NULL) == -1) {
        perror("sigaction SIGCHLD");
        return EXIT_FAILURE;
    }
    printf("--- mmap() Shared Anonymous Mapping IPC Demo ---\n");

    // Create a shared anonymous mapping
    // MAP_SHARED retains shared-update semantics across fork, not disk durability.
    // MAP_ANONYMOUS provides zero-initialized memory without an ordinary backing file.
    char *shared_mem = mmap(NULL, SHARED_MEM_SIZE, PROT_READ | PROT_WRITE,
                            MAP_SHARED | MAP_ANONYMOUS, -1, 0);

    if (shared_mem == MAP_FAILED) {
        perror("mmap failed");
        exit(EXIT_FAILURE);
    }

    printf("[INFO] Shared memory mapped at address: %p\n", (void *)shared_mem);

    // Initialize shared memory
    strncpy(shared_mem, "Initial message from Parent", SHARED_MEM_SIZE - 1);
    shared_mem[SHARED_MEM_SIZE - 1] = '\0';

    /* Otherwise both processes could flush copies of the pre-fork stdout buffer. */
    if (fflush(stdout) == EOF) {
        perror("fflush before fork");
        failed = 1;
        goto cleanup;
    }

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork failed");
        failed = 1;
        goto cleanup;
    } else if (pid == 0) {
        // Child Process
        printf("[CHILD] Started. Reading shared memory: '%s'\n", shared_mem);
        
        printf("[CHILD] Modifying shared memory...\n");
        strncpy(shared_mem, "Hello from Child Process!", SHARED_MEM_SIZE - 1);
        
        shared_mem[SHARED_MEM_SIZE - 1] = '\0';
        // No msync is needed: waitpid completion orders the parent's later read.

        // Unmap memory in child before exiting
        if (munmap(shared_mem, SHARED_MEM_SIZE) == -1) {
            perror("munmap failed in child");
            return EXIT_FAILURE;
        }
        printf("[CHILD] Memory unmapped and exiting.\n");
        return EXIT_SUCCESS;
    } else {
        // Parent Process
        // Wait for child to finish
        int status;
        pid_t waited;
        do {
            waited = waitpid(pid, &status, 0);
        } while (waited == -1 && errno == EINTR);
        if (waited == -1) {
            perror("waitpid failed");
            failed = 1;
            goto cleanup;
        }
        if (WIFSIGNALED(status)) {
            fprintf(stderr, "Child terminated by signal %d\n", WTERMSIG(status));
            failed = 1;
            goto cleanup;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
            fprintf(stderr, "Child did not exit successfully\n");
            failed = 1;
            goto cleanup;
        }

        printf("\n[PARENT] Child has exited.\n");
        printf("[PARENT] Reading shared memory modified by child: '%s'\n", shared_mem);

    }

cleanup:
    // Parent releases its mapping even on fflush/fork/wait/child failure.
    if (munmap(shared_mem, SHARED_MEM_SIZE) == -1) {
        perror("munmap failed in parent");
        failed = 1;
    } else {
        printf("[PARENT] Memory unmapped.\n");
    }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

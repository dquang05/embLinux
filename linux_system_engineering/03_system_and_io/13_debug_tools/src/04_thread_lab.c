/* sync is the baseline; order warns about lock order without concurrent deadlock. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void required(int error, const char *operation) {
    if (error) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        /* A failed lock/unlock/join leaves ownership/completion uncertain.
           Terminate all workers; never inspect results or destroy live locks. */
        _Exit(EXIT_FAILURE);
    }
}

struct state { pthread_mutex_t lock; int count; };

static void *increment(void *arg) {
    struct state *s = arg;
    for (int i = 0; i < 5000; ++i) {
        required(pthread_mutex_lock(&s->lock), "lock");
        ++s->count;
        required(pthread_mutex_unlock(&s->lock), "unlock");
    }
    return NULL;
}

static int synchronized_count(void) {
    struct state s = {PTHREAD_MUTEX_INITIALIZER, 0};
    pthread_t threads[2];
    size_t created = 0;
    int failed = 0;
    for (; created < 2; ++created) {
        int error = pthread_create(&threads[created], NULL, increment, &s);
        if (error) { fprintf(stderr, "pthread_create: %s\n", strerror(error)); failed = 1; break; }
    }
    for (size_t i = 0; i < created; ++i) required(pthread_join(threads[i], NULL), "join");
    /* Only successfully joined workers can contribute to a result inspected here. */
    if (!failed && s.count != 10000) failed = 1;
    required(pthread_mutex_destroy(&s.lock), "destroy");
    if (!failed && (printf("sync count=%d\n", s.count) < 0 || fflush(stdout) == EOF)) failed = 1;
    return failed;
}

static int order_warning(void) {
    pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER, b = PTHREAD_MUTEX_INITIALIZER;
    required(pthread_mutex_lock(&a), "lock A");
    required(pthread_mutex_lock(&b), "lock B");
    required(pthread_mutex_unlock(&b), "unlock B");
    required(pthread_mutex_unlock(&a), "unlock A");
    required(pthread_mutex_lock(&b), "lock B");
    required(pthread_mutex_lock(&a), "lock A");
    required(pthread_mutex_unlock(&a), "unlock A");
    required(pthread_mutex_unlock(&b), "unlock B");
    required(pthread_mutex_destroy(&a), "destroy A");
    required(pthread_mutex_destroy(&b), "destroy B");
    /* One thread: an ordering diagnostic is possible, a circular wait is not. */
    return puts("order mode finished; no concurrent deadlock occurred.") == EOF || fflush(stdout) == EOF;
}

int main(int argc, char **argv) {
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "sync") == 0)) return synchronized_count();
    if (argc == 2 && strcmp(argv[1], "order") == 0) return order_warning();
    fputs("Usage: 04_thread_lab [sync|order]\n", stderr);
    return 2;
}

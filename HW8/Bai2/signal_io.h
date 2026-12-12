#ifndef HW8_SIGNAL_IO_H
#define HW8_SIGNAL_IO_H
#include "../common.h"
#include <sys/select.h>

/* SIGIO stays blocked outside pselect(), avoiding the check/wait race. */
typedef struct { sigset_t old_mask, wait_mask; } SignalIO;
static volatile sig_atomic_t io_notification;
static volatile sig_atomic_t io_stopping;

static void io_handler(int signo) { (void)signo; io_notification = 1; }
static void io_stop(int signo) { (void)signo; io_stopping = 1; }

static int enable_signal_io(int fd, SignalIO *state) {
    sigset_t block;
    struct sigaction action;
    int flags;
    sigemptyset(&block); sigaddset(&block, SIGIO);
    if (sigprocmask(SIG_BLOCK, &block, &state->old_mask) < 0) return 0;
    state->wait_mask = state->old_mask; sigdelset(&state->wait_mask, SIGIO);
    memset(&action, 0, sizeof(action)); sigemptyset(&action.sa_mask);
    action.sa_handler = io_handler;
    if (sigaction(SIGIO, &action, NULL) < 0) goto fail;
    action.sa_handler = io_stop;
    if (sigaction(SIGINT, &action, NULL) < 0 ||
        sigaction(SIGTERM, &action, NULL) < 0) goto fail;
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETOWN, getpid()) < 0 ||
        fcntl(fd, F_SETFL, flags | O_NONBLOCK | O_ASYNC) < 0) goto fail;
    return 1;
fail:
    sigprocmask(SIG_SETMASK, &state->old_mask, NULL);
    return 0;
}
/* No readiness fd_set is used: SIGIO is the socket wake-up source. */
static int wait_for_sigio(SignalIO *state, const struct timespec *timeout) {
    int result;
    if (io_stopping) return -1;
    result = pselect(0, NULL, NULL, NULL, timeout, &state->wait_mask);
    if (result < 0 && errno != EINTR) return -1;
    return result == 0 ? 0 : 1;
}
static void finish_signal_io(int fd, SignalIO *state) {
    close(fd);
    sigprocmask(SIG_SETMASK, &state->old_mask, NULL);
}
#endif

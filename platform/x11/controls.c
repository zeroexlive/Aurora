#include "controls.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/*
 * Control state and actions are obtained from small external tools
 * (nmcli, bluetoothctl, pactl, brightnessctl, playerctl). They are
 * always executed directly with a fixed argv array: no shell is
 * involved, so no argument can be reinterpreted as shell syntax.
 * Every child gets a hard deadline and is killed if it overruns.
 */

#define CAPTURE_TIMEOUT_MS 2000
#define ACTION_TIMEOUT_MS 3000

static long long monotonic_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* Reap pid, waiting at most timeout_ms. Returns true on exit status 0. */
static bool wait_with_timeout(pid_t pid, int timeout_ms)
{
    long long deadline = monotonic_ms() + timeout_ms;
    for (;;) {
        int status;
        pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == pid)
            return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (done < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        if (monotonic_ms() >= deadline) {
            kill(pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
                ;
            return false;
        }
        struct timespec pause = {0, 10 * 1000 * 1000};
        nanosleep(&pause, NULL);
    }
}

static void child_redirect(int stdout_fd)
{
    int devnull = open("/dev/null", O_WRONLY);
    if (devnull >= 0) {
        dup2(devnull, STDERR_FILENO);
        if (stdout_fd < 0)
            dup2(devnull, STDOUT_FILENO);
        if (devnull > STDERR_FILENO)
            close(devnull);
    }
    if (stdout_fd >= 0) {
        dup2(stdout_fd, STDOUT_FILENO);
        if (stdout_fd > STDERR_FILENO)
            close(stdout_fd);
    }
    setenv("LC_ALL", "C", 1);
}

/*
 * Run argv directly and capture the first n-1 bytes of stdout.
 * Output beyond that is drained and discarded so the child cannot
 * block on a full pipe. Returns false on spawn failure, timeout,
 * nonzero exit, or empty output. The captured text has any trailing
 * CR/LF removed; interior newlines are kept.
 */
static bool capture(char *const argv[], char *buf, size_t n)
{
    if (n == 0)
        return false;
    buf[0] = '\0';

    int pipefd[2];
    if (pipe(pipefd) != 0)
        return false;
    fcntl(pipefd[0], F_SETFD, FD_CLOEXEC);
    fcntl(pipefd[1], F_SETFD, FD_CLOEXEC);

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return false;
    }
    if (pid == 0) {
        close(pipefd[0]);
        child_redirect(pipefd[1]);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(pipefd[1]);

    size_t used = 0;
    bool timed_out = false;
    long long deadline = monotonic_ms() + CAPTURE_TIMEOUT_MS;
    for (;;) {
        long long remaining = deadline - monotonic_ms();
        if (remaining <= 0) {
            timed_out = true;
            break;
        }
        struct pollfd pfd = {.fd = pipefd[0], .events = POLLIN};
        int ready = poll(&pfd, 1, (int)remaining);
        if (ready < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (ready == 0) {
            timed_out = true;
            break;
        }
        char chunk[512];
        ssize_t got = read(pipefd[0], chunk, sizeof chunk);
        if (got < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (got == 0)
            break;
        if (used + 1 < n) {
            size_t room = n - 1 - used;
            size_t take = (size_t)got < room ? (size_t)got : room;
            memcpy(buf + used, chunk, take);
            used += take;
            buf[used] = '\0';
        }
    }
    close(pipefd[0]);

    if (timed_out) {
        kill(pid, SIGKILL);
        int status;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            ;
        return false;
    }
    if (!wait_with_timeout(pid, CAPTURE_TIMEOUT_MS))
        return false;
    if (used == 0)
        return false;
    while (used > 0 && (buf[used - 1] == '\n' || buf[used - 1] == '\r'))
        buf[--used] = '\0';
    return buf[0] != '\0';
}

/* Run argv directly, discarding output. Returns true on exit status 0. */
static bool run_action(char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        child_redirect(-1);
        execvp(argv[0], argv);
        _exit(127);
    }
    return wait_with_timeout(pid, ACTION_TIMEOUT_MS);
}

static int percent(const char *s)
{
    const char *p = strchr(s, '%');
    if (!p)
        return -1;
    const char *q = p;
    while (q > s && isdigit((unsigned char)q[-1]))
        q--;
    if (q == p)
        return -1;
    long v = strtol(q, NULL, 10);
    return v >= 0 && v <= 150 ? (int)v : -1;
}

/* First battery capacity under /sys/class/power_supply, or -1. */
static int battery_capacity(void)
{
    DIR *dir = opendir("/sys/class/power_supply");
    if (!dir)
        return -1;
    char best[256] = "";
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, "BAT", 3) != 0)
            continue;
        if (best[0] == '\0' || strcmp(entry->d_name, best) < 0)
            snprintf(best, sizeof best, "%s", entry->d_name);
    }
    closedir(dir);
    if (best[0] == '\0')
        return -1;

    char path[512];
    int written = snprintf(path, sizeof path,
                           "/sys/class/power_supply/%s/capacity", best);
    if (written < 0 || (size_t)written >= sizeof path)
        return -1;
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    char buf[64];
    bool ok = fgets(buf, sizeof buf, f) != NULL;
    fclose(f);
    if (!ok)
        return -1;
    int value = atoi(buf);
    return value >= 0 && value <= 100 ? value : -1;
}

static control_state snapshot(void)
{
    control_state s = {-1, -1, -1, -1, -1, -1, "No media player"};
    char b[4096];

    char *wifi_argv[] = {"nmcli", "radio", "wifi", NULL};
    if (capture(wifi_argv, b, sizeof b))
        s.wifi = !strcmp(b, "enabled") ? 1 : !strcmp(b, "disabled") ? 0 : -1;

    char *bluetooth_argv[] = {"bluetoothctl", "show", NULL};
    if (capture(bluetooth_argv, b, sizeof b)) {
        const char *powered = strstr(b, "Powered:");
        if (powered)
            s.bluetooth = strstr(powered, "yes") ? 1
                          : strstr(powered, "no") ? 0 : -1;
    }

    char *volume_argv[] = {"pactl", "get-sink-volume", "@DEFAULT_SINK@", NULL};
    if (capture(volume_argv, b, sizeof b))
        s.volume = percent(b);

    char *mute_argv[] = {"pactl", "get-sink-mute", "@DEFAULT_SINK@", NULL};
    if (capture(mute_argv, b, sizeof b))
        s.mute = strstr(b, "yes") ? 1 : strstr(b, "no") ? 0 : -1;

    char *brightness_argv[] = {"brightnessctl", "-m", NULL};
    if (capture(brightness_argv, b, sizeof b))
        s.brightness = percent(b);

    char *media_argv[] = {"playerctl", "metadata", "--format",
                          "{{title}}", NULL};
    if (capture(media_argv, b, sizeof b))
        snprintf(s.media, sizeof s.media, "%.95s", b);

    s.battery = battery_capacity();
    return s;
}

void controls_init(controls *c)
{
    *c = (controls){.fd = -1,
                    .state = {-1, -1, -1, -1, -1, -1, "Not queried"}};
}

bool controls_request(controls *c, int action, int value, int xfd)
{
    if (c->busy || action < 0 || action > 8 || value < 0 || value > 100)
        return false;
    int f[2];
    if (pipe(f) != 0)
        return false;
    pid_t pid = fork();
    if (pid < 0) {
        close(f[0]);
        close(f[1]);
        return false;
    }
    if (pid == 0) {
        signal(SIGCHLD, SIG_DFL);
        close(f[0]);
        if (xfd >= 0)
            close(xfd);

        char percent_arg[16];
        snprintf(percent_arg, sizeof percent_arg, "%d%%", value);
        char brightness_arg[16];
        snprintf(brightness_arg, sizeof brightness_arg, "%d%%",
                 value < 5 ? 5 : value);

        char *wifi_argv[] = {"nmcli", "radio", "wifi",
                             value ? "on" : "off", NULL};
        char *bluetooth_argv[] = {"bluetoothctl", "power",
                                  value ? "on" : "off", NULL};
        char *volume_argv[] = {"pactl", "set-sink-volume",
                               "@DEFAULT_SINK@", percent_arg, NULL};
        char *brightness_argv[] = {"brightnessctl", "set",
                                   brightness_arg, NULL};
        char *mute_argv[] = {"pactl", "set-sink-mute",
                             "@DEFAULT_SINK@", "toggle", NULL};
        char *play_argv[] = {"playerctl", "play-pause", NULL};
        char *previous_argv[] = {"playerctl", "previous", NULL};
        char *next_argv[] = {"playerctl", "next", NULL};

        char *const *argv = NULL;
        switch (action) {
        case 1: argv = wifi_argv; break;
        case 2: argv = bluetooth_argv; break;
        case 3: argv = volume_argv; break;
        case 4: argv = brightness_argv; break;
        case 5: argv = mute_argv; break;
        case 6: argv = play_argv; break;
        case 7: argv = previous_argv; break;
        case 8: argv = next_argv; break;
        default: break;
        }
        if (argv)
            run_action(argv);

        control_state s = snapshot();
        ssize_t written = write(f[1], &s, sizeof s);
        (void)written;
        close(f[1]);
        _exit(0);
    }
    close(f[1]);
    fcntl(f[0], F_SETFL, O_NONBLOCK);
    fcntl(f[0], F_SETFD, FD_CLOEXEC);
    c->fd = f[0];
    c->busy = true;
    return true;
}

bool controls_poll(controls *c)
{
    if (!c->busy)
        return false;
    control_state s;
    ssize_t n = read(c->fd, &s, sizeof s);
    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
        return false;
    if (n == (ssize_t)sizeof s)
        c->state = s;
    close(c->fd);
    c->fd = -1;
    c->busy = false;
    return true;
}

void controls_close(controls *c)
{
    if (c->fd >= 0)
        close(c->fd);
    c->fd = -1;
    c->busy = false;
}

/*
 * nura-login USER COMMAND [ARGUMENT...]
 *
 * Starts Nura's desktop inside a proper login session, as a login screen would: PAM service "nura-login"
 * (pam_elogind) registers it with the login service, which then lets the desktop change the brightness. Without that
 * registration everything still starts, only the brightness control is missing.
 * If the login service does not answer within 8 seconds, the program starts itself again without it.
 * Runs as root, stays as the parent, closes the session when the desktop ends.
 */
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <security/pam_appl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t child;
static char **again;
static char plain[] = "nura-login-plain";

static void too_slow(int sig)
{
	(void)sig;
	again[0] = plain;
	execv("/proc/self/exe", again);
	_exit(126);
}

static void pass_on(int sig)
{
	if (child > 0)
		kill(child, sig);
}

static int no_talk(int n, const struct pam_message **m, struct pam_response **r, void *data)
{
	(void)m; (void)data;
	*r = calloc(n, sizeof(**r));
	return *r ? PAM_SUCCESS : PAM_BUF_ERR;
}

int main(int argc, char **argv)
{
	struct pam_conv conv = { no_talk, NULL };
	pam_handle_t *pam = NULL;
	struct passwd *pw;
	int ret, status = 1, open = 0;

	if (argc < 3 || !(pw = getpwnam(argv[1]))) {
		fprintf(stderr, "nura-login: USER COMMAND [ARGUMENT...]\n");
		return 2;
	}
	again = argv;
	if (!strcmp(argv[0], plain)) {
		sigset_t all;

		sigemptyset(&all);
		sigprocmask(SIG_SETMASK, &all, NULL);
		ret = PAM_ABORT;
	} else {
		signal(SIGALRM, too_slow);
		alarm(8);
		ret = pam_start("nura-login", argv[1], &conv, &pam);
	}
	if (ret == PAM_SUCCESS) {
		pam_set_item(pam, PAM_TTY, "tty1");
		pam_putenv(pam, "XDG_SEAT=seat0");
		pam_putenv(pam, "XDG_VTNR=1");
		pam_putenv(pam, "XDG_SESSION_TYPE=wayland");
		pam_putenv(pam, "XDG_SESSION_CLASS=user");
		pam_putenv(pam, "XDG_SESSION_DESKTOP=phosh");
		ret = pam_open_session(pam, PAM_SILENT);
		open = ret == PAM_SUCCESS;
	}
	alarm(0);
	fprintf(stderr, "nura-login: session %s\n", open ? (pam_getenv(pam, "XDG_SESSION_ID") ?: "without a number") : pam ? pam_strerror(pam, ret) : "left out");

	signal(SIGTERM, pass_on);
	signal(SIGINT, pass_on);
	signal(SIGHUP, pass_on);
	child = fork();
	if (child == 0) {
		static const char *const keep[] = { "XDG_SESSION_ID", "XDG_SEAT", "XDG_VTNR", "XDG_SESSION_CLASS", "XDG_SESSION_DESKTOP" };

		signal(SIGTERM, SIG_DFL);
		signal(SIGINT, SIG_DFL);
		signal(SIGHUP, SIG_DFL);
		for (unsigned i = 0; open && i < sizeof(keep) / sizeof(*keep); i++)
			if (pam_getenv(pam, keep[i]))
				setenv(keep[i], pam_getenv(pam, keep[i]), 1);
		setenv("HOME", pw->pw_dir, 1);
		setenv("USER", pw->pw_name, 1);
		setenv("LOGNAME", pw->pw_name, 1);
		setenv("SHELL", "/bin/sh", 1);
		if (initgroups(pw->pw_name, pw->pw_gid) || setgid(pw->pw_gid) || setuid(pw->pw_uid)) {
			perror("nura-login: user");
			_exit(126);
		}
		execvp(argv[2], argv + 2);
		perror("nura-login: command");
		_exit(127);
	}
	while (child > 0 && waitpid(child, &status, 0) < 0 && errno == EINTR)
		;
	if (open)
		pam_close_session(pam, PAM_SILENT);
	if (pam)
		pam_end(pam, ret);
	return child > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

/*
 * serve.c: run a command beside a small server, for the tests.
 *
 * usage: serve count script command [arg ...]
 *
 * The server listens on 127.0.0.2, away from the programs that look for their
 * own servers on 127.0.0.1. In the arguments of the command, PORT stands for
 * its port. It takes count connections, one after the other, and runs the bash
 * script on each, with the connection as its standard input and output. What
 * the script has to say about a client that left early goes nowhere. It finds
 * the port in its environment as PORT, and the number of the connection, from
 * 1 on, as CONN.
 */

#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "util.h"

const char progname[] = "serve";

/*
 * run starts a command, with the connection fd if that is not negative, and
 * returns its process.
 */
static pid_t
run(char *argv[], int fd)
{
	pid_t pid;

	pid = fork();
	if (pid < 0)
		error("fork: %s", strerror(errno));
	if (pid == 0) {
		if (fd >= 0) {
			dup2(fd, 0);
			dup2(fd, 1);
			close(fd);
			if (freopen("/dev/null", "w", stderr) == NULL)
				exit(1);
		}
		execvp(argv[0], argv);
		error("%s: %s", argv[0], strerror(errno));
	}
	return pid;
}

int
main(int argc, char *argv[])
{
	struct sockaddr_in addr;
	char conn[16], port[16];
	char bash[] = "bash", option[] = "-c", *script[4];
	socklen_t len;
	pid_t pid;
	int count, fd, i, listener, status;

	if (argc < 4) {
		fprintf(stderr,
		    "usage: serve count script command [arg ...]\n");
		exit(2);
	}
	listener = socket(AF_INET, SOCK_STREAM, 0);
	memset(&addr, 0, sizeof addr);
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK + 1);
	len = sizeof addr;
	if (listener < 0 ||
	    bind(listener, (struct sockaddr *)&addr, len) != 0 ||
	    listen(listener, 8) != 0 ||
	    getsockname(listener, (struct sockaddr *)&addr, &len) != 0)
		error("%s", strerror(errno));
	fcntl(listener, F_SETFD, FD_CLOEXEC);
	snprintf(port, sizeof port, "%d", ntohs(addr.sin_port));
	setenv("PORT", port, 1);
	for (i = 3; i < argc; i++) {
		if (strcmp(argv[i], "PORT") == 0)
			argv[i] = port;
	}
	script[0] = bash;
	script[1] = option;
	script[2] = argv[2];
	script[3] = NULL;

	/* a parent that ignores the signal would leave wait without a status */
	signal(SIGCHLD, SIG_DFL);
	/* a command that does not connect fails its test */
	alarm(60);
	pid = run(argv + 3, -1);
	count = (int)strtol(argv[1], NULL, 10);
	for (i = 1; i <= count; i++) {
		snprintf(conn, sizeof conn, "%d", i);
		setenv("CONN", conn, 1);
		fd = accept(listener, NULL, NULL);
		if (fd < 0)
			error("accept: %s", strerror(errno));
		waitpid(run(script, fd), NULL, 0);
		close(fd);
	}
	close(listener);
	waitpid(pid, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

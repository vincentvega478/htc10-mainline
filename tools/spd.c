/* spd SECONDS: tiny speed-test server on port 9009, ends by itself. First byte 'u' = we send, 'd' = we receive. */
#include <arpa/inet.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
static char b[262144];
int main(int c, char **v)
{
	int one = 1, l = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(9009) };

	alarm(c > 1 ? atoi(v[1]) : 60);
	signal(SIGPIPE, SIG_IGN);
	setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	if (bind(l, (void *)&a, sizeof(a)) || listen(l, 1))
		return 1;
	for (;;) {
		int s = accept(l, 0, 0);

		if (s < 0 || read(s, b, 1) != 1) { close(s); continue; }
		if (b[0] == 'u')
			while (write(s, b, sizeof(b)) > 0) ;
		else
			while (read(s, b, sizeof(b)) > 0) ;
		close(s);
	}
}

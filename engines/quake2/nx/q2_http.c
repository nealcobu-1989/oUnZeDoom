// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// q2_http.c - one plain HTTP GET for Q2PRO's server list (http://q2servers.com/?raw=2), which upstream does with
// libcurl. HTTP/1.0, http:// only, no redirects, a few seconds at most, 256 KB at most.
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define LIMIT (256 * 1024)
#define WAIT_MS 4000

static int wait_for(int s, short what) { struct pollfd p = { s, what, 0 }; return poll(&p, 1, WAIT_MS) > 0; }

// Returns the body's length and a malloc'ed, zero-ended copy; -1 on any failure.
int nxq2_http_get(const char *url, char **out)
{
	char host[128], req[512];
	*out = NULL;
	if (strncmp(url, "http://", 7)) return -1;
	url += 7;
	size_t n = strcspn(url, "/:?");
	if (!n || n >= sizeof host) return -1;
	memcpy(host, url, n);
	host[n] = 0;
	const char *port = "80", *path = url + n;
	char portbuf[8];
	if (*path == ':')
	{
		size_t pn = strcspn(++path, "/?");
		if (!pn || pn >= sizeof portbuf) return -1;
		memcpy(portbuf, path, pn);
		portbuf[pn] = 0;
		port = portbuf;
		path += pn;
	}
	int rl = snprintf(req, sizeof req, "GET %s%s HTTP/1.0\r\nHost: %s\r\nUser-Agent: q2pro\r\nConnection: close\r\n\r\n",
		*path == '/' ? "" : "/", path, host);
	if (rl <= 0 || rl >= (int)sizeof req) return -1;

	struct addrinfo hints, *ai = NULL;
	memset(&hints, 0, sizeof hints);
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(host, port, &hints, &ai) || !ai) return -1;
	int s = socket(ai->ai_family, SOCK_STREAM, 0);
	if (s < 0) { freeaddrinfo(ai); return -1; }
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	int rc = connect(s, ai->ai_addr, ai->ai_addrlen), err = errno;
	freeaddrinfo(ai);
	char *buf = NULL;
	int len = 0, ok = 0;
	if (rc && err != EINPROGRESS) goto done;
	if (!wait_for(s, POLLOUT)) goto done;
	socklen_t el = sizeof err;
	err = 0;
	if (getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) || err) goto done;
	if (send(s, req, rl, 0) != rl) goto done;
	if (!(buf = malloc(LIMIT + 1))) goto done;
	for (time_t t0 = time(NULL); len < LIMIT && time(NULL) - t0 < 10;)
	{
		if (!wait_for(s, POLLIN)) goto done;
		ssize_t r = recv(s, buf + len, LIMIT - len, 0);
		if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) continue;
		if (r < 0) goto done;
		if (!r) { ok = 1; break; }
		len += r;
	}
done:
	close(s);
	if (ok)
	{
		buf[len] = 0;
		char *body = strstr(buf, "\r\n\r\n");
		if (body && len > 12 && !strncmp(buf, "HTTP/1.", 7) && !strncmp(buf + 8, " 200", 4))
		{
			body += 4;
			len -= (int)(body - buf);
			memmove(buf, body, len + 1);
			*out = buf;
			return len;
		}
	}
	free(buf);
	return -1;
}

#include <poll.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <sys/socket.h>
#include <netinet/ip.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <time.h>
#include "ping.h"
#include "print.h"
#include "const.h"
#include "rcv.h"

static int	poll_sock(int sock)
{
	struct pollfd		pfd = {.fd = sock, .events = POLLIN};
	int 				ready = poll(&pfd, 1, 10);

	if (ready <= 0)
	{
		if (errno == EINTR || ready == 0)
			return 0;
		dprintf(2, "%s: poll error: %s\n", PROG_NAME, strerror(errno));
		return -1;
	}
	if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
	{
		dprintf(2, "%s: socket error\n", PROG_NAME);
		return -1;
	}
	return 1;
}

static int	get_msg(int sock, char *buf, char *cbuf, struct sockaddr_in *addr, struct msghdr *msg)
{
	struct iovec	iov = {.iov_base = buf, .iov_len = RCV_BUF_SIZ};
	int				ret;

	msg->msg_name = addr;
	msg->msg_namelen = sizeof(*addr);
	msg->msg_iov = &iov;
	msg->msg_iovlen = 1;
	msg->msg_control = cbuf;
	msg->msg_controllen = CMSG_SPACE(sizeof(int));

	ret = recvmsg(sock, msg, 0);
	if (ret < (int)sizeof(struct icmphdr))
	{
		if (ret < 0 && errno == EINTR)
			return 0;
		dprintf(2, "%s: recvmsg error: %s\n", PROG_NAME, strerror(errno));
		return -1;
	}
	return ret;
}

static int	get_ttl(struct msghdr *msg)
{
	struct cmsghdr *cmsg = CMSG_FIRSTHDR(msg);
	int				ttl = -1;

	while (cmsg != NULL)
	{
		if (cmsg->cmsg_level == IPPROTO_IP && cmsg->cmsg_type == IP_TTL)
		{
			memcpy(&ttl, CMSG_DATA(cmsg), sizeof(ttl));
			return ttl;
		}
		 cmsg = CMSG_NXTHDR(msg, cmsg);
	}
	return ttl;
}

static double	get_ttr(char *buf)
{
	struct timespec sent, now;

	memcpy(&sent, buf + sizeof(struct icmphdr), sizeof(sent));
	clock_gettime(CLOCK_MONOTONIC_RAW, &now);
	return (now.tv_sec - sent.tv_sec) * 1000.0 + (now.tv_nsec - sent.tv_nsec) / 1000000.0;
}

int try_rcv(int sock, bool quiet, stats_t *stats)
{
	char				buf[RCV_BUF_SIZ];
	struct icmphdr 		*icmp = (struct icmphdr *)buf;
	char				cbuf[CMSG_SPACE(sizeof(int))];
	struct sockaddr_in	addr;
	struct msghdr		msg = {0};
	int					ret = poll_sock(sock);
	double				ttr;

	if (ret <= 0)
		return ret;
	ret = get_msg(sock, buf, cbuf, &addr, &msg);
	if (ret <= 0)
		return ret;
	ttr = get_ttr(buf);
	if (!quiet)
		printf("%d bytes from %s: icmp_seq=%u ttl=%d time=%.3f ms\n",
			ret, inet_ntoa(addr.sin_addr), ntohs(icmp->un.echo.sequence), get_ttl(&msg), ttr);
	update_stats(stats, ttr);
	return 1;
}

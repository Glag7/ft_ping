#include <sys/socket.h>
#include <netinet/ip.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <signal.h>
#include <netdb.h>
#include <time.h>
#include "const.h"
#include "ping.h"
#include "print.h"
#include "rcv.h"

extern volatile sig_atomic_t	g_flag;

static int get_addr(struct sockaddr *addr, char *host)
{
    struct sockaddr_in	ipv4;
    struct addrinfo		hints = {0};
    struct addrinfo		*res;
    int					err;

    memset(addr, 0, sizeof(struct sockaddr));
    ipv4.sin_family = AF_INET;
    ipv4.sin_port = 0;
    if (inet_pton(AF_INET, host, &ipv4.sin_addr) == 1)
    {
        memcpy(addr, &ipv4, sizeof(ipv4));
        return 0;
    }
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    err = getaddrinfo(host, NULL, &hints, &res);
    if (err)
    {
        dprintf(2, "%s: unknown host\n", PROG_NAME);
        return 1;
    }
    memcpy(addr, res->ai_addr, sizeof(struct sockaddr_in));
    freeaddrinfo(res);
    return 0;
}

static unsigned short	checksum(const void *b, size_t len)
{
    const unsigned short	*buf = b;
    unsigned int	sum = 0;

	while (len > 1)
	{
        sum += *buf++;
		len -= 2;
	}
    if (len)
        sum += *(unsigned char *)buf;
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    return ~sum;
}

static void build_pkt(ping_t *pkt, unsigned short count)
{
    struct timespec tv;
    
	memset(pkt, 0, sizeof(*pkt));

    pkt->hdr.type = ICMP_ECHO;
    pkt->hdr.code = 0;
    pkt->hdr.un.echo.sequence = htons(count);
    pkt->hdr.un.echo.id = htons(getpid());

	clock_gettime(CLOCK_MONOTONIC_RAW, &tv);
    memcpy(pkt->msg, &tv, sizeof(tv));

    for (size_t i = sizeof(tv); i < sizeof(pkt->msg) - 1; ++i)
        pkt->msg[i] = '0' + (i % 10);
    pkt->msg[sizeof(pkt->msg) - 1] = '\0';

    pkt->hdr.checksum = 0;
    pkt->hdr.checksum = checksum(pkt, sizeof(*pkt));
}

static bool	is_delta_bigger(struct timespec *start, struct timespec *end, size_t seconds)
{
	return (size_t)((end->tv_sec - start->tv_sec) * 1000000000 + (end->tv_nsec - start->tv_nsec))
																		> seconds * 1000000000;
}

int	do_ping(char **argv, specs_t *specs, int sock)
{
	struct sockaddr addr;
	ping_t			pkt;
	struct			timespec start, last, now;
	size_t			i = 0;
	stats_t			stats;
	
	while (*argv)
	{	
		if (get_addr(&addr, *argv))
			return 1;
		memset(&stats, 0, sizeof(stats));
		print_start(*argv, &addr, specs->verbose);
		clock_gettime(CLOCK_MONOTONIC_RAW, &start);
		clock_gettime(CLOCK_MONOTONIC_RAW, &now);
		i = 0;
		while (!g_flag && i < specs->count && !is_delta_bigger(&start, &now, specs->timeout))
		{
			if (i == 0 || is_delta_bigger(&last, &now, specs->interval))
			{
				build_pkt(&pkt, i);
				++i;
				if (sendto(sock, &pkt, sizeof(pkt), 0, &addr, sizeof(addr)) != sizeof(pkt))
				{
					dprintf(2, "%s: sendto error: %s\n", PROG_NAME, strerror(errno));
					return 2;
				}
				clock_gettime(CLOCK_MONOTONIC_RAW, &last);
			}
			if (try_rcv(sock, specs->quiet, &stats) < 0)
				return 1;
			clock_gettime(CLOCK_MONOTONIC_RAW, &now);
		}
		if (try_rcv(sock, specs->quiet, &stats) < 0)
			return 1;
		print_stats(*argv, &stats, i);
		++argv;
	}
	return 0;
}

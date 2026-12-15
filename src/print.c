#include <stdio.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <math.h>
#include "ping.h"
#include "print.h"

void	print_start(const char *s, struct sockaddr *addr, bool verbose)
{
	char	*ip_str = inet_ntoa(((struct sockaddr_in *)addr)->sin_addr);
	char	fstring[] = "PING %s (%s): %d data bytes, id 0x%x = %d\n";
	pid_t	pid = getpid();

	if (!verbose)
	{
		fstring[27] = '\n';
		fstring[28] = '\0';
	}
	printf(fstring, s, ip_str, sizeof(ping_t) - sizeof(struct icmphdr), pid, pid);
}

void	update_stats(stats_t *stats, double ttr)
{
	++stats->size;
	if (ttr < stats->min || stats->min == 0.)
		stats->min = ttr;
	if (ttr > stats->max)
		stats->max = ttr;
	stats->sum += ttr;
	stats->sum2 += ttr * ttr;
	stats->avg = stats->sum / stats->size;
	stats->dev = sqrt(stats->size * stats->sum2 - stats->sum * stats->sum) / stats->size;
}

void	print_stats(const char *s, const stats_t *stats, size_t sent)
{
	printf("--- %s ping statistics ---\n", s);
	printf("%zu packets transmitted, %zu packets received, %zu%% packet loss\n",
		sent, stats->size, (sent - stats->size) * 100 / sent);
	if (!stats->size)
		return;
	printf("round-trip min/avg/max/stddev = %.3f/%.3f/%.3f/%.3f ms\n",
		stats->min, stats->avg, stats->max, stats->dev);
}

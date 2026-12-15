#ifndef PRINT_H
# define PRINT_H

#include <sys/socket.h>
#include <stdbool.h>

typedef struct stats_s
{
	size_t	size;
	double	min;
	double	max;
	double	sum;
	double	sum2;
	double	avg;
	double	dev;
}	stats_t;

void	print_start(const char *s, struct sockaddr *addr, bool verbose);
void	print_stats(const char *s, const stats_t *stats, size_t sent);
void	update_stats(stats_t *stats, double ttr);

#endif

#ifndef RCV_H
# define RCV_H

#include <stdbool.h>
#include "print.h"

# define RCV_BUF_SIZ 256

int	try_rcv(int sock, bool quiet, stats_t *stats);

#endif

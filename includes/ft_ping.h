#ifndef FT_PING_H
#define FT_PING_H

#include <stdio.h>
#include <stdint.h>
#include <signal.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <math.h>

/* Running totals, printed as the summary when ping stops. */
struct ping_stats
{
	unsigned long transmitted;
	unsigned long received;
	double rtt_min;
	double rtt_max;
	double rtt_sum;
	double rtt_sum_sq; /* sum of squares, for the standard deviation */
};

#include "icmp.h"
#include "global.h"

int ft_ping(char *address, const int flags[FLAG_COUNT]);

#endif

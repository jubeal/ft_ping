#include "ft_ping.h"

/*
** Resolves `host` (an IPv4 address like "8.8.8.8" or a domain name like
** "google.com") into a linked list of addresses.
** Returns the list on success (free it with freeaddrinfo), or NULL if the
** host can't be resolved.
*/
static struct addrinfo *resolve_host(const char *host)
{
	struct addrinfo hints;
	struct addrinfo *result;
	struct in_addr tmp;
	int error_code;

	memset(&hints, 0, sizeof hints);
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_RAW;
	hints.ai_protocol = IPPROTO_ICMP;

	// Already a numeric IPv4 address: tell getaddrinfo to skip the DNS lookup.
	if (inet_pton(AF_INET, host, &tmp) == 1)
		hints.ai_flags = AI_NUMERICHOST;

	error_code = getaddrinfo(host, NULL, &hints, &result);
	if (error_code != 0)
	{
		fprintf(stderr, "%s", MSG_RESOLVE_ERROR);
		return (NULL);
	}
	return (result);
}

/*
** Tries to open a raw ICMP socket for each address in `results`, in order.
** On success, returns the socket fd and stores the address it was opened for
** in `*chosen`. Returns -1 on failure.
*/
static int connect_host(struct addrinfo *results, struct addrinfo **chosen)
{
	struct addrinfo *rp;
	int sfd;
	int last_errno;

	last_errno = 0;
	for (rp = results; rp != NULL; rp = rp->ai_next)
	{
		sfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
		if (sfd != -1)
		{
			*chosen = rp;
			return (sfd);
		}
		// Raw sockets need root: every other address would fail the same way.
		if (errno == EPERM || errno == EACCES)
		{
			fprintf(stderr, "%s", MSG_NEED_ROOT);
			return (-1);
		}
		last_errno = errno;
	}
	fprintf(stderr, MSG_SOCKET_ERROR, strerror(last_errno));
	return (-1);
}

/* Set by the SIGINT handler: the ping loop stops at its next check. */
static volatile sig_atomic_t g_stop = 0;

static void on_sigint(int sig)
{
	(void)sig;
	g_stop = 1;
}

/*
** No SA_RESTART: Ctrl-C must interrupt the blocking recvfrom so the loop
** notices g_stop right away instead of after the receive timeout.
*/
static void install_sigint_handler(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof sa);
	sa.sa_handler = on_sigint;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	if (sigaction(SIGINT, &sa, NULL) == -1)
		perror(MSG_PERROR_SIGACTION);
}

static void record_reply(struct ping_stats *stats, double rtt)
{
	if (stats->received == 0 || rtt < stats->rtt_min)
		stats->rtt_min = rtt;
	if (stats->received == 0 || rtt > stats->rtt_max)
		stats->rtt_max = rtt;
	stats->rtt_sum += rtt;
	stats->rtt_sum_sq += rtt * rtt;
	stats->received++;
}

/*
** Same summary as inetutils ping:
**   --- 8.8.8.8 ping statistics ---
**   3 packets transmitted, 3 packets received, 0% packet loss
**   round-trip min/avg/max/stddev = 9.873/10.214/10.597/0.296 ms
** The round-trip line only appears if at least one reply came back.
*/
static void print_stats(const char *host, const struct ping_stats *stats)
{
	double avg;
	double variance;

	printf(MSG_STATS_TITLE, host);
	printf(MSG_STATS_PACKETS, stats->transmitted,
				 stats->received);
	if (stats->transmitted > 0)
		printf(MSG_STATS_LOSS,
					 (stats->transmitted - stats->received) * 100 / stats->transmitted);
	printf(MSG_STATS_END);
	if (stats->received > 0)
	{
		avg = stats->rtt_sum / stats->received;
		variance = stats->rtt_sum_sq / stats->received - avg * avg;
		// Rounding can push it a hair below 0 when every rtt is the same.
		if (variance < 0)
			variance = 0;
		printf(MSG_STATS_RTT,
					 stats->rtt_min, avg, stats->rtt_max, sqrt(variance));
	}
	fflush(stdout);
}

/*
** Prints every reply that arrives until `deadline` is reached (or Ctrl-C).
** The receive timeout is set to the time left, so the next packet goes out
** exactly one second after the previous one, however fast the reply came.
*/
static void receive_until(int sfd, const int flags[FLAG_COUNT],
													const struct timeval *deadline,
													struct ping_stats *stats)
{
	struct timeval now;
	struct timeval left;
	double rtt;
	int ret;

	while (!g_stop)
	{
		gettimeofday(&now, NULL);
		timersub(deadline, &now, &left);
		// A zero timeout would mean "block forever": stop before that.
		if (left.tv_sec < 0 || (left.tv_sec == 0 && left.tv_usec <= 0))
			return;
		if (setsockopt(sfd, SOL_SOCKET, SO_RCVTIMEO, &left, sizeof left) == -1)
		{
			perror(MSG_PERROR_SETSOCKOPT);
			return;
		}
		ret = receive_echo(sfd, &rtt, flags);
		if (ret == -1)
			return;
		if (ret == 0)
			record_reply(stats, rtt);
	}
}

/*
** Pings `address` once per second until Ctrl-C, then prints the statistics.
** `flags` are the command-line flags (indexes in global.h): FLAG_VERBOSE adds
** the id to the header and the quoted packet to ICMP errors.
** Returns the program's exit status, like inetutils ping:
**   0 if at least one reply was received,
**   1 if none was, or if ping couldn't start (unknown host, no socket).
*/
int ft_ping(char *address, const int flags[FLAG_COUNT])
{
	struct addrinfo *results;
	struct addrinfo *chosen;
	struct sockaddr_in *addr;
	char ip[INET_ADDRSTRLEN];
	struct timeval deadline;
	struct timeval interval;
	struct ping_stats stats;
	uint16_t seq;
	int sfd;

	results = resolve_host(address);
	if (results == NULL)
		return (1);

	sfd = connect_host(results, &chosen);
	if (sfd == -1)
	{
		freeaddrinfo(results);
		return (1);
	}

	addr = (struct sockaddr_in *)chosen->ai_addr;
	inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof ip);
	if (flags[FLAG_VERBOSE])
		printf(MSG_HEADER_VERBOSE, address, ip, ICMP_DATA_SIZE, echo_id(),
					 echo_id());
	else
		printf(MSG_HEADER, address, ip, ICMP_DATA_SIZE);
	fflush(stdout);

	install_sigint_handler();
	interval.tv_sec = 1;
	interval.tv_usec = 0;
	seq = 0;
	memset(&stats, 0, sizeof stats);
	while (!g_stop)
	{
		gettimeofday(&deadline, NULL);
		timeradd(&deadline, &interval, &deadline);
		if (send_echo(sfd, chosen->ai_addr, chosen->ai_addrlen, seq) == 0)
			stats.transmitted++;
		seq++;
		receive_until(sfd, flags, &deadline, &stats);
	}
	print_stats(address, &stats);

	close(sfd);
	freeaddrinfo(results);
	if (stats.received == 0)
		return (1);
	return (0);
}

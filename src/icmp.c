#include "icmp.h"

/*
** Internet checksum (RFC 1071): one's complement of the one's complement sum
** of all 16-bit words. The receiver recomputes it over the same bytes
** (checksum field included) and must get 0.
*/
static uint16_t checksum(const void *data, size_t len)
{
	const uint16_t *p;
	uint32_t sum;

	p = data;
	sum = 0;
	while (len > 1)
	{
		sum += *p++;
		len -= 2;
	}
	if (len == 1)
		sum += *(const uint8_t *)p;
	while (sum >> 16)
		sum = (sum & 0xFFFF) + (sum >> 16);
	return ((uint16_t)~sum);
}

/*
** Raw ICMP sockets receive every ICMP packet that reaches the machine, so we
** tag our requests with our pid to recognise our own replies.
*/
uint16_t echo_id(void)
{
	return ((uint16_t)(getpid() & 0xFFFF));
}

/*
** Builds an ICMP Echo Request (8-byte header + 56 data bytes, like ping) and
** sends it to `dest`. The send time goes at the start of the data so the
** reply carries it back and we can compute the round-trip time.
** Returns 0 on success, -1 on failure.
*/
int send_echo(int sfd, const struct sockaddr *dest, socklen_t destlen,
							uint16_t seq)
{
	struct echo_packet packet;
	struct timeval now;
	size_t i;

	memset(&packet, 0, sizeof packet);
	packet.hdr.type = ICMP_ECHO;
	packet.hdr.code = 0;
	packet.hdr.un.echo.id = htons(echo_id());
	packet.hdr.un.echo.sequence = htons(seq);

	gettimeofday(&now, NULL);
	memcpy(packet.data, &now, sizeof now);
	for (i = sizeof now; i < sizeof packet.data; i++)
		packet.data[i] = (unsigned char)i;

	// Computed last, over the whole packet, with the checksum field still 0.
	packet.hdr.checksum = checksum(&packet, sizeof packet);

	if (sendto(sfd, &packet, sizeof packet, 0, dest, destlen) == -1)
	{
		perror(MSG_PERROR_SENDTO);
		return (-1);
	}
	return (0);
}

/*
** Text inetutils ping prints for each Destination Unreachable / Time Exceeded
** code. Unknown codes get a generic message instead.
*/
static const char *icmp_error_str(uint8_t type, uint8_t code)
{
	static const char *unreach[] = {
		MSG_UNREACH_NET,				 /* 0  ICMP_NET_UNREACH */
		MSG_UNREACH_HOST,				 /* 1  ICMP_HOST_UNREACH */
		MSG_UNREACH_PROTOCOL,		 /* 2  ICMP_PROT_UNREACH */
		MSG_UNREACH_PORT,				 /* 3  ICMP_PORT_UNREACH */
		MSG_UNREACH_FRAG_NEEDED,		 /* 4  ICMP_FRAG_NEEDED */
		MSG_UNREACH_SR_FAILED,								 /* 5  ICMP_SR_FAILED */
		MSG_UNREACH_NET_UNKNOWN,										 /* 6  ICMP_NET_UNKNOWN */
		MSG_UNREACH_HOST_UNKNOWN,												 /* 7  ICMP_HOST_UNKNOWN */
		MSG_UNREACH_HOST_ISOLATED,											 /* 8  ICMP_HOST_ISOLATED */
		NULL,																	 /* 9  ICMP_NET_ANO */
		NULL,																	 /* 10 ICMP_HOST_ANO */
		MSG_UNREACH_NET_TOS, /* 11 ICMP_NET_UNR_TOS */
		MSG_UNREACH_HOST_TOS,		 /* 12 ICMP_HOST_UNR_TOS */
		MSG_UNREACH_FILTERED,										 /* 13 ICMP_PKT_FILTERED */
		MSG_UNREACH_PREC_VIOLATION,								 /* 14 ICMP_PREC_VIOLATION */
		MSG_UNREACH_PREC_CUTOFF,									 /* 15 ICMP_PREC_CUTOFF */
	};

	if (type == ICMP_DEST_UNREACH)
	{
		if (code < sizeof unreach / sizeof *unreach && unreach[code] != NULL)
			return (unreach[code]);
		return (MSG_UNREACH_OTHER);
	}
	if (code == ICMP_EXC_TTL)
		return (MSG_EXCEEDED_TTL);
	if (code == ICMP_EXC_FRAGTIME)
		return (MSG_EXCEEDED_FRAGTIME);
	return (MSG_EXCEEDED_OTHER);
}

/*
** An ICMP error carries a copy of the packet that caused it: its IP header
** followed by (at least) its first 8 bytes, i.e. our ICMP header. `icmp` points
** at the error's ICMP header, `len` bytes are available from there.
** Returns 1 if the quoted packet is one of our Echo Requests, 0 otherwise.
*/
static int is_our_error(const unsigned char *icmp, size_t len)
{
	struct iphdr inner_ip;
	struct icmphdr inner_icmp;
	size_t inner_hlen;

	if (len < sizeof(struct icmphdr) + sizeof inner_ip)
		return (0);
	memcpy(&inner_ip, icmp + sizeof(struct icmphdr), sizeof inner_ip);
	inner_hlen = inner_ip.ihl * 4;
	if (inner_ip.protocol != IPPROTO_ICMP || inner_hlen < sizeof inner_ip)
		return (0);
	if (len < sizeof(struct icmphdr) + inner_hlen + sizeof inner_icmp)
		return (0);
	memcpy(&inner_icmp, icmp + sizeof(struct icmphdr) + inner_hlen,
				 sizeof inner_icmp);
	return (inner_icmp.type == ICMP_ECHO &&
					ntohs(inner_icmp.un.echo.id) == echo_id());
}

/*
** -v: prints the IP header and the ICMP fields of the packet an ICMP error
** quotes (layout in global.h). is_our_error() already checked that the whole
** inner IP header and 8 bytes of ICMP header are there.
*/
static void print_quoted_packet(const unsigned char *icmp)
{
	const unsigned char *inner;
	const unsigned char *inner_icmp;
	struct iphdr ip;
	char src[INET_ADDRSTRLEN];
	char dst[INET_ADDRSTRLEN];
	size_t hlen;
	size_t i;

	inner = icmp + sizeof(struct icmphdr);
	memcpy(&ip, inner, sizeof ip);
	hlen = ip.ihl * 4;
	inner_icmp = inner + hlen;

	printf(MSG_VERBOSE_DUMP_TITLE);
	for (i = 0; i < sizeof ip; i++)
		printf(MSG_VERBOSE_DUMP_BYTE, inner[i], (i % 2) ? " " : "");
	printf(MSG_VERBOSE_END);

	inet_ntop(AF_INET, &ip.saddr, src, sizeof src);
	inet_ntop(AF_INET, &ip.daddr, dst, sizeof dst);
	printf(MSG_VERBOSE_IP_TITLE);
	printf(MSG_VERBOSE_IP_FIELDS, ip.version, ip.ihl, ip.tos, ntohs(ip.tot_len),
				 ntohs(ip.id), (ntohs(ip.frag_off) & 0xe000) >> 13,
				 ntohs(ip.frag_off) & 0x1fff, ip.ttl, ip.protocol, ntohs(ip.check),
				 src, dst);
	for (i = sizeof ip; i < hlen; i++)
		printf(MSG_VERBOSE_IP_OPTION, inner[i]);
	printf(MSG_VERBOSE_END);

	printf(MSG_VERBOSE_ICMP, inner_icmp[0], inner_icmp[1],
				 (unsigned)(ntohs(ip.tot_len) - hlen));
	if (inner_icmp[0] == ICMP_ECHO || inner_icmp[0] == ICMP_ECHOREPLY)
		printf(MSG_VERBOSE_ICMP_ECHO, inner_icmp[4] * 256 + inner_icmp[5],
					 inner_icmp[6] * 256 + inner_icmp[7]);
	printf(MSG_VERBOSE_END);
}

/*
** Prints an ICMP error like inetutils ping:
**   92 bytes from _gateway (192.168.1.1): Time to live exceeded
** The sender's name comes from a reverse DNS lookup; without one, only the
** address is shown. With -v, the quoted packet follows. `raw` points at the
** error's ICMP header in the received buffer.
*/
static void print_icmp_error(const struct sockaddr_in *from, size_t icmp_len,
														 const struct icmphdr *icmp,
														 const unsigned char *raw, int verbose)
{
	char ip[INET_ADDRSTRLEN];
	char name[NI_MAXHOST];

	inet_ntop(AF_INET, &from->sin_addr, ip, sizeof ip);
	if (getnameinfo((const struct sockaddr *)from, sizeof *from, name,
									sizeof name, NULL, 0, NI_NAMEREQD) == 0)
		printf(MSG_ICMP_FROM_NAMED, icmp_len, name, ip);
	else
		printf(MSG_ICMP_FROM, icmp_len, ip);
	printf(MSG_ICMP_ERROR_END, icmp_error_str(icmp->type, icmp->code));
	if (verbose)
		print_quoted_packet(raw);
	fflush(stdout);
}

/*
** Prints an Echo Reply like ping:
**   64 bytes from 8.8.8.8: icmp_seq=0 ttl=117 time=12.345 ms
** The send time is read back from the start of the data. Returns the rtt (ms).
*/
static double print_echo_reply(const unsigned char *buf, size_t n, size_t hlen,
															 const struct iphdr *ip,
															 const struct icmphdr *icmp,
															 const struct sockaddr_in *from,
															 const struct timeval *now)
{
	struct timeval sent;
	char from_ip[INET_ADDRSTRLEN];
	double rtt;

	rtt = 0.0;
	if (n >= hlen + sizeof *icmp + sizeof sent)
	{
		memcpy(&sent, buf + hlen + sizeof *icmp, sizeof sent);
		rtt = (now->tv_sec - sent.tv_sec) * 1000.0 +
					(now->tv_usec - sent.tv_usec) / 1000.0;
	}
	inet_ntop(AF_INET, &from->sin_addr, from_ip, sizeof from_ip);
	printf(MSG_ECHO_REPLY, n - hlen,
				 from_ip, ntohs(icmp->un.echo.sequence), ip->ttl, rtt);
	fflush(stdout);
	return (rtt);
}

/*
** Waits for the next packet that concerns us and prints it:
**  - an Echo Reply with our id: stores its round-trip time (ms) in `*rtt_out`;
**  - a Destination Unreachable / Time Exceeded about one of our requests.
** Everything else (other programs' ICMP traffic) is skipped.
** `flags` are the command-line flags: with FLAG_VERBOSE, ICMP errors also show
** the packet they quote.
** Returns 0 for an Echo Reply, 2 for an ICMP error, 1 on timeout or signal,
** -1 on error.
*/
int receive_echo(int sfd, double *rtt_out, const int flags[FLAG_COUNT])
{
	unsigned char buf[2048];
	struct sockaddr_in from;
	socklen_t fromlen;
	struct iphdr ip;
	struct icmphdr icmp;
	struct timeval now;
	ssize_t n;
	size_t hlen;

	while (1)
	{
		fromlen = sizeof from;
		n = recvfrom(sfd, buf, sizeof buf, 0, (struct sockaddr *)&from, &fromlen);
		if (n == -1)
		{
			// Timeout, or interrupted by a signal (Ctrl-C): let the caller decide.
			if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
				return (1);
			perror(MSG_PERROR_RECVFROM);
			return (-1);
		}
		gettimeofday(&now, NULL);

		// A raw socket hands us the IP header too; its length is ihl * 4 bytes.
		// memcpy into local structs avoids unaligned reads from `buf`.
		if ((size_t)n < sizeof ip)
			continue;
		memcpy(&ip, buf, sizeof ip);
		hlen = ip.ihl * 4;
		if ((size_t)n < hlen + sizeof icmp)
			continue;
		memcpy(&icmp, buf + hlen, sizeof icmp);

		if (icmp.type == ICMP_ECHOREPLY && ntohs(icmp.un.echo.id) == echo_id())
		{
			*rtt_out = print_echo_reply(buf, (size_t)n, hlen, &ip, &icmp, &from,
																	&now);
			return (0);
		}
		if ((icmp.type == ICMP_DEST_UNREACH || icmp.type == ICMP_TIME_EXCEEDED) &&
				is_our_error(buf + hlen, (size_t)n - hlen))
		{
			print_icmp_error(&from, (size_t)n - hlen, &icmp, buf + hlen,
											 flags[FLAG_VERBOSE]);
			return (2);
		}
	}
}

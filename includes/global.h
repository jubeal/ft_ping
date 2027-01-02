#ifndef GLOBAL_H
#define GLOBAL_H

/* ---------------------------------------------------------------- flags -- */

/*
** Index of each flag in the flags array: flags[FLAG_HELP] is 1 if "-?" was
** given, 0 otherwise.
** To add a flag: add its index before FLAG_COUNT here, then its short and
** long names in g_flags below.
*/
enum e_flag
{
	FLAG_HELP = 0,					 /* -? */
	FLAG_VERBOSE = 1,				 /* -v */
	FLAG_N_PACKETS = 2,			 /* -c N */
	FLAG_QUIET = 3,					 /* -q */
	FLAG_NUMERIC_OUTPUT = 4, /* -n */
	FLAG_TTL = 5,						 /* --ttl=N */
	FLAG_PAYLOAD_SIZE = 6,	 /* -s N*/
	FLAG_COUNT							 /* number of flags: keep it last */
};

/* The two spellings of one option, e.g. "-v" and "--verbose" */
struct s_flag
{
	const char *short_name;
	const char *long_name;
};

/*
** The short and long names of each flag, at the index given by its e_flag
** value. Both names set the same row of the flags array.
** static const: every file that includes this header gets its own read-only
** copy, so there is no definition to share between files.
*/
static const struct s_flag g_flags[FLAG_COUNT] = {
		[FLAG_HELP] = {"-?", "--help"},
		[FLAG_VERBOSE] = {"-v", "--verbose"},
		[FLAG_N_PACKETS] = {"-c", "--count="},
		[FLAG_QUIET] = {"-q", "--quiet"},
		[FLAG_NUMERIC_OUTPUT] = {"-n", "--numeric"},
		[FLAG_TTL] = {"", "--ttl="},
		[FLAG_PAYLOAD_SIZE] = {"-s", "--size="}};

/* -------------------------------------------------------------- messages -- */

/*
** Every message ft_ping displays.
** Format strings use the usual printf conversions: keep the same %s / %lu /
** %zu / %u / %.3f, in the same order, when changing a message.
** Adjacent string literals are joined by the compiler, so
** PROG_NAME ": sendto" becomes "ft_ping: sendto".
*/

#define PROG_NAME "ft_ping"

/* ------------------------------------------------------------ help (-?) -- */

#define MSG_HELP                                                          \
	"Usage: " PROG_NAME " [OPTION...] HOST ...\n"                           \
	"Send ICMP ECHO_REQUEST packets to network hosts.\n"                    \
	"\n"                                                                    \
	" Options valid for all request types:\n"                               \
	"\n"                                                                    \
	"  -c, --count=NUMBER         stop after sending NUMBER packets\n"      \
	"  -n, --numeric              do not resolve host addresses\n"          \
	"      --ttl=N                specify N as time-to-live\n"              \
	"  -v, --verbose              verbose output\n"                         \
	"\n"                                                                    \
	" Options valid for --echo requests:\n"                                 \
	"\n"                                                                    \
	"  -q, --quiet                quiet output\n"                           \
	"  -s, --size=NUMBER          send NUMBER data octets\n"                \
	"\n"                                                                    \
	"  -?, --help                 give this help list\n"

/* ------------------------------------------------------- usage errors ---- */

/* Second line of every usage error */
#define MSG_TRY_HELP "Try '" PROG_NAME " --help' for more information.\n"

#define MSG_MISSING_HOST PROG_NAME ": missing host operand\n" MSG_TRY_HELP
/* the unknown letter, e.g. 'z' for -z */
#define MSG_INVALID_OPTION PROG_NAME ": invalid option -- '%c'\n" MSG_TRY_HELP
/* the whole argument, e.g. '--zzz' */
#define MSG_UNRECOGNIZED_OPTION \
	PROG_NAME ": unrecognized option '%s'\n" MSG_TRY_HELP

/* -------------------------------------------------------- setup errors --- */

/* host, then the resolver's error text */
#define MSG_RESOLVE_ERROR PROG_NAME ": unknown host\n"
#define MSG_NEED_ROOT                                 \
	PROG_NAME ": raw sockets require root privileges, " \
						"try: sudo " PROG_NAME " <host>\n"
/* strerror() text */
#define MSG_SOCKET_ERROR PROG_NAME ": socket: %s\n"

/* Prefixes passed to perror(), which appends ": <reason>\n" */
#define MSG_PERROR_SIGACTION PROG_NAME ": sigaction"
#define MSG_PERROR_SETSOCKOPT PROG_NAME ": setsockopt"
#define MSG_PERROR_SENDTO PROG_NAME ": sendto"
#define MSG_PERROR_RECVFROM PROG_NAME ": recvfrom"

/* ------------------------------------------------------------- pinging --- */

/* host, ip, data bytes */
#define MSG_HEADER "PING %s (%s): %d data bytes\n"
/* -v: host, ip, data bytes, id in hex, same id in decimal */
#define MSG_HEADER_VERBOSE "PING %s (%s): %d data bytes, id 0x%04x = %u\n"

/* bytes, ip, icmp_seq, ttl, time (ms) */
#define MSG_ECHO_REPLY "%zu bytes from %s: icmp_seq=%u ttl=%u time=%.3f ms\n"

/* Start of an ICMP error line, followed by one of the MSG_ICMP_* texts.
	 bytes, name, ip / bytes, ip */
#define MSG_ICMP_FROM_NAMED "%zu bytes from %s (%s): "
#define MSG_ICMP_FROM "%zu bytes from %s: "
/* the error's text */
#define MSG_ICMP_ERROR_END "%s\n"

/* ---------------------------------------- ICMP Destination Unreachable --- */

#define MSG_UNREACH_NET "Destination Net Unreachable"
#define MSG_UNREACH_HOST "Destination Host Unreachable"
#define MSG_UNREACH_PROTOCOL "Destination Protocol Unreachable"
#define MSG_UNREACH_PORT "Destination Port Unreachable"
#define MSG_UNREACH_FRAG_NEEDED "Fragmentation needed and DF set"
#define MSG_UNREACH_SR_FAILED "Source Route Failed"
#define MSG_UNREACH_NET_UNKNOWN "Network Unknown"
#define MSG_UNREACH_HOST_UNKNOWN "Host Unknown"
#define MSG_UNREACH_HOST_ISOLATED "Host Isolated"
#define MSG_UNREACH_NET_TOS "Destination Network Unreachable At This TOS"
#define MSG_UNREACH_HOST_TOS "Destination Host Unreachable At This TOS"
#define MSG_UNREACH_FILTERED "Packet Filtered"
#define MSG_UNREACH_PREC_VIOLATION "Precedence Violation"
#define MSG_UNREACH_PREC_CUTOFF "Precedence Cutoff"
/* any other Destination Unreachable code */
#define MSG_UNREACH_OTHER "Destination Unreachable"

/* ------------------------------------------------- ICMP Time Exceeded ---- */

#define MSG_EXCEEDED_TTL "Time to live exceeded"
#define MSG_EXCEEDED_FRAGTIME "Frag reassembly time exceeded"
/* any other Time Exceeded code */
#define MSG_EXCEEDED_OTHER "Time Exceeded"

/* ------------------------------------------ -v: ICMP error details ----- */
/*
** With -v, an ICMP error line is followed by the packet it quotes:
**   IP Hdr Dump:
**    4500 0054 2f6a 4000 0101 7d4d c0a8 010a 0808 0808
**   Vr HL TOS  Len   ID Flg  off TTL Pro  cks      Src	Dst	Data
**    4  5  00 0054 2f6a   2 0000  01  01 7d4d 192.168.1.10  8.8.8.8
**   ICMP: type 8, code 0, size 64, id 0x5e2b, seq 0x0000
*/
#define MSG_VERBOSE_DUMP_TITLE "IP Hdr Dump:\n "
/* one byte; the second %s is " " after every second byte, "" otherwise */
#define MSG_VERBOSE_DUMP_BYTE "%02x%s"
#define MSG_VERBOSE_IP_TITLE \
	"Vr HL TOS  Len   ID Flg  off TTL Pro  cks      Src\tDst\tData\n"
/* version, header length, tos, total length, id, flags, fragment offset,
	 ttl, protocol, checksum, source ip, destination ip */
#define MSG_VERBOSE_IP_FIELDS \
	" %1x  %1x  %02x %04x %04x   %1x %04x  %02x  %02x %04x %s  %s "
/* one byte of IP options, if any */
#define MSG_VERBOSE_IP_OPTION "%02x"
/* type, code, size */
#define MSG_VERBOSE_ICMP "ICMP: type %u, code %u, size %u"
/* id, sequence (only for Echo / Echo Reply) */
#define MSG_VERBOSE_ICMP_ECHO ", id 0x%04x, seq 0x%04x"
#define MSG_VERBOSE_END "\n"

/* ---------------------------------------------------------- statistics --- */

/* host */
#define MSG_STATS_TITLE "--- %s ping statistics ---\n"
/* transmitted, received */
#define MSG_STATS_PACKETS "%lu packets transmitted, %lu packets received"
/* loss percentage (printed only if something was transmitted) */
#define MSG_STATS_LOSS ", %lu%% packet loss"
#define MSG_STATS_END "\n"
/* min, avg, max, stddev (ms) */
#define MSG_STATS_RTT "round-trip min/avg/max/stddev = %.3f/%.3f/%.3f/%.3f ms\n"

#endif

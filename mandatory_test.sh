#!/usr/bin/env bash
#
# mandatory_test.sh - check that a binary behaves like a basic inetutils-2.0 ping
#                     (options: -v, -?)
#
# Usage: ./mandatory_test.sh [-r <reference_ping>] [-R] [-d <seconds>] <binary>
#
#   -r <ref>   inetutils-2.0 ping used as reference (default: /usr/local/bin/ping)
#   -R         do not compare with the reference
#   -d <sec>   how long each ping run lasts before SIGINT (default: 3.5)
#
# Raw ICMP sockets need privileges: run with sudo, or give the binary the
# capability once with `sudo setcap cap_net_raw=ep ./ft_ping`.

set -u

# ---------------------------------------------------------------- colors ----
if [ -t 1 ]; then
	RESET=$'\033[0m'; BOLD=$'\033[1m'; DIM=$'\033[2m'
	RED=$'\033[31m'; GREEN=$'\033[32m'; YELLOW=$'\033[33m'; BLUE=$'\033[34m'; CYAN=$'\033[36m'
else
	RESET=; BOLD=; DIM=; RED=; GREEN=; YELLOW=; BLUE=; CYAN=
fi

# ------------------------------------------------------------- arguments ----
REF="/usr/local/bin/ping"
DURATION="3.5"

usage() {
	echo "Usage: $0 [-r <reference_ping>] [-R] [-d <seconds>] <binary>" >&2
	exit 2
}

while getopts ":r:d:Rh" opt; do
	case "$opt" in
		r) REF="$OPTARG" ;;
		R) REF="" ;;
		d) DURATION="$OPTARG" ;;
		*) usage ;;
	esac
done
shift $((OPTIND - 1))
[ $# -eq 1 ] || usage

BIN="$1"
case "$BIN" in */*) ;; *) BIN="./$BIN" ;; esac
[ -x "$BIN" ] || { echo "${RED}error:${RESET} '$BIN' is not an executable file" >&2; exit 2; }
if [ -n "$REF" ]; then
	if ! [ -x "$REF" ]; then
		echo "${RED}error:${RESET} reference '$REF' not found (use -r <path>, or -R to skip the comparison)" >&2; exit 2
	fi
	if ! "$REF" --version 2>/dev/null | grep -q 'GNU inetutils) 2\.0'; then
		echo "${YELLOW}warning:${RESET} '$REF' does not report itself as GNU inetutils 2.0" >&2
	fi
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

PASS=0
FAIL=0
SKIP=0

# --------------------------------------------------------------- helpers ----

# run <mode> <cmd> [args...]
#   mode "ping":  run for $DURATION seconds then send SIGINT (like Ctrl+C)
#   mode "quick": the command must exit by itself within 3 seconds
# Sets OUT / ERR (file paths) and RC (exit status). RC=124 in quick mode = hung.
run() {
	local mode="$1"; shift
	OUT="$TMP/out"; ERR="$TMP/err"
	local pid wd
	# job control on: the background command gets its own process group and
	# does not inherit an ignored SIGINT, exactly like a terminal Ctrl+C
	set -m
	"$@" >"$OUT" 2>"$ERR" </dev/null &
	pid=$!
	if [ "$mode" = "ping" ]; then
		sleep "$DURATION"
		kill -INT "$pid" 2>/dev/null
		( sleep 3; kill -KILL "$pid" 2>/dev/null ) &   # watchdog: must stop after SIGINT
	else
		( sleep 3; kill -KILL "$pid" 2>/dev/null ) &   # watchdog: must exit by itself
	fi
	wd=$!
	wait "$pid" 2>/dev/null
	RC=$?
	if kill -0 "$wd" 2>/dev/null; then
		kill "$wd" 2>/dev/null
		wait "$wd" 2>/dev/null
	elif [ "$mode" = "quick" ]; then
		RC=124   # had to be killed: it hung
	fi
	set +m
}

section() { printf "\n${BLUE}${BOLD}== %s ==${RESET}\n" "$1"; }

CUR_OK=1
CUR_MSG=""
begin() { CUR_NAME="$1"; CUR_OK=1; CUR_MSG=""; }

# expect <description> <condition command...>
expect() {
	local desc="$1"; shift
	if ! "$@"; then
		CUR_OK=0
		CUR_MSG+="      ${RED}✘${RESET} $desc"$'\n'
	fi
}

end() {
	if [ "$CUR_OK" -eq 1 ]; then
		PASS=$((PASS + 1))
		printf "  ${GREEN}✔${RESET} %s\n" "$CUR_NAME"
	else
		FAIL=$((FAIL + 1))
		printf "  ${RED}✘ %s${RESET}\n%s" "$CUR_NAME" "$CUR_MSG"
		printf "      ${DIM}exit status: %s${RESET}\n" "$RC"
		if [ -s "$OUT" ]; then
			printf "      ${DIM}stdout:${RESET}\n"; sed 's/^/        | /' "$OUT" | head -15
		fi
		if [ -s "$ERR" ]; then
			printf "      ${DIM}stderr:${RESET}\n"; sed 's/^/        | /' "$ERR" | head -15
		fi
	fi
}

skip() { SKIP=$((SKIP + 1)); printf "  ${YELLOW}➜ skipped:${RESET} %s ${DIM}(%s)${RESET}\n" "$1" "$2"; }

# Small predicates usable with expect
rc_is()        { [ "$RC" -eq "$1" ]; }
not_signaled() { [ "$RC" -lt 124 ]; }   # 124 = hung, >128 = killed by a signal
empty()        { [ ! -s "$1" ]; }
has()          { grep -Eq -- "$2" "$1"; }          # has <file> <regex>
first_line()   { head -n1 "$1" | grep -Eq -- "$2"; }
count_is()     { [ "$(grep -Ec -- "$2" "$1")" -eq "$3" ]; }
count_between(){ local n; n=$(grep -Ec -- "$2" "$1"); [ "$n" -ge "$3" ] && [ "$n" -le "$4" ]; }

# Regexes describing inetutils-2.0 output
re_ip='[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}'
re_float='[0-9]+\.[0-9]{3}'

re_header() {  # re_header <host> <ip>
	printf '^PING %s \\(%s\\): 56 data bytes$' "$1" "${2//./\\.}"
}
re_header_v() {
	printf '^PING %s \\(%s\\): 56 data bytes, id 0x[0-9a-f]{4} = [0-9]+$' "$1" "${2//./\\.}"
}
re_reply() {  # re_reply <ip>
	printf '^64 bytes from %s: icmp_seq=[0-9]+ ttl=[0-9]+ time=%s ms$' "${1//./\\.}" "$re_float"
}
re_stats_title() { printf '^--- %s ping statistics ---$' "$1"; }
re_stats='^[0-9]+ packets transmitted, [0-9]+ packets received, [0-9]+% packet loss$'
re_rtt="^round-trip min/avg/max/stddev = $re_float/$re_float/$re_float/$re_float ms$"

# Sequence numbers start at 0 and are consecutive
seq_ok() {
	grep -Eo 'icmp_seq=[0-9]+' "$OUT" | cut -d= -f2 |
		awk 'NR-1 != $1 { bad=1 } END { exit (NR == 0 || bad) }'
}

# The statistics line agrees with the replies printed
stats_consistent() {
	local line tx rx loss replies
	line=$(grep -E "$re_stats" "$OUT") || return 1
	tx=$(awk '{print $1}' <<<"$line")
	rx=$(awk '{print $4}' <<<"$line")
	loss=$(sed -E 's/.* ([0-9]+)% packet loss/\1/' <<<"$line")
	replies=$(grep -Ec '^[0-9]+ bytes from ' "$OUT")
	[ "$rx" -eq "$replies" ] && [ "$tx" -ge "$rx" ] &&
		[ "$loss" -eq $(( tx == 0 ? 0 : (tx - rx) * 100 / tx )) ]
}

# min <= avg <= max, stddev >= 0
rtt_consistent() {
	grep -E "$re_rtt" "$OUT" | sed -E 's/.* = ([^ ]+) ms/\1/' |
		awk -F/ '{ exit !($1 <= $2 && $2 <= $3 && $4 >= 0) }'
}

# "id 0xNNNN = N" on the -v header: both numbers are the same value
id_consistent() {
	local line hex dec
	line=$(head -n1 "$OUT" | grep -Eo 'id 0x[0-9a-f]+ = [0-9]+$') || return 1
	hex=$(sed -E 's/id 0x([0-9a-f]+) = .*/\1/' <<<"$line")
	dec=$(sed -E 's/.* = ([0-9]+)/\1/' <<<"$line")
	[ $((16#$hex)) -eq "$dec" ]
}

# ------------------------------------------------------------ pre-checks ----
printf "${BOLD}Testing ${CYAN}%s${RESET}${BOLD} against inetutils-2.0 ping behaviour${RESET}\n" "$BIN"
printf "${DIM}each ping run lasts %ss before SIGINT${RESET}\n" "$DURATION"
[ -n "$REF" ] && printf "${DIM}reference: %s${RESET}\n" "$REF"
if [ "$(id -u)" -ne 0 ] && ! { [ -u "$BIN" ] || getcap "$BIN" 2>/dev/null | grep -q cap_net_raw; }; then
	printf "${YELLOW}warning:${RESET} not root and %s has no cap_net_raw: raw ICMP sockets may be refused\n" "$BIN"
	printf "         ${DIM}run with sudo, or: sudo setcap cap_net_raw=ep %s${RESET}\n" "$BIN"
fi

# ---------------------------------------------------------- basic usage -----
section "Basic ping"

for target in "localhost:127.0.0.1" "127.0.0.1:127.0.0.1"; do
	host="${target%%:*}"; ip="${target##*:}"
	run ping "$BIN" "$host"
	begin "ping $host"
	expect "exits normally on SIGINT with status 0 (got $RC)" rc_is 0
	expect "first line is 'PING $host ($ip): 56 data bytes'" first_line "$OUT" "$(re_header "$host" "$ip")"
	expect "reply lines match '64 bytes from $ip: icmp_seq=N ttl=N time=N.NNN ms'" \
		count_between "$OUT" "$(re_reply "$ip")" 1 100
	expect "no malformed reply line" count_is "$OUT" '^[0-9]+ bytes from ' "$(grep -Ec "$(re_reply "$ip")" "$OUT")"
	expect "one packet per second (~${DURATION%.*}-$(( ${DURATION%.*} + 1 )) replies)" \
		count_between "$OUT" "$(re_reply "$ip")" "${DURATION%.*}" "$(( ${DURATION%.*} + 1 ))"
	expect "icmp_seq starts at 0 and increments by 1" seq_ok
	expect "'--- $host ping statistics ---' is printed" has "$OUT" "$(re_stats_title "$host")"
	expect "'N packets transmitted, N packets received, N% packet loss' is printed" has "$OUT" "$re_stats"
	expect "statistics agree with the replies printed" stats_consistent
	expect "'round-trip min/avg/max/stddev = a/b/c/d ms' is printed" has "$OUT" "$re_rtt"
	expect "round-trip values are consistent (min <= avg <= max)" rtt_consistent
	expect "statistics are the last lines of output" bash -c "tail -n1 '$OUT' | grep -Eq '$re_rtt'"
	expect "nothing written on stderr" empty "$ERR"
	end
done

# A real hostname resolved through DNS (needs network access)
EXT_HOST="google.com"
if ext_ip=$(getent ahostsv4 "$EXT_HOST" 2>/dev/null | awk 'NR==1 {print $1}') && [ -n "$ext_ip" ]; then
	run ping "$BIN" "$EXT_HOST"
	begin "ping $EXT_HOST (DNS resolution)"
	expect "header is 'PING $EXT_HOST (<ipv4>): 56 data bytes'" \
		first_line "$OUT" "^PING $EXT_HOST \\($re_ip\\): 56 data bytes$"
	expect "replies come from an IPv4 address" has "$OUT" "^64 bytes from $re_ip: icmp_seq=0 "
	expect "'--- $EXT_HOST ping statistics ---' is printed" has "$OUT" "$(re_stats_title "$EXT_HOST")"
	expect "statistics agree with the replies printed" stats_consistent
	expect "exits with status 0" rc_is 0
	end
else
	skip "ping $EXT_HOST" "no DNS / network"
fi

# Nobody answers: TEST-NET-1 address (RFC 5737)
run ping "$BIN" 192.0.2.1
begin "ping 192.0.2.1 (no answer)"
expect "header is printed" first_line "$OUT" "$(re_header 192.0.2.1 192.0.2.1)"
expect "no reply line" count_is "$OUT" ' bytes from ' 0
expect "statistics report 0 received / 100% packet loss" \
	has "$OUT" '^[0-9]+ packets transmitted, 0 packets received, 100% packet loss$'
expect "no round-trip line when nothing was received" count_is "$OUT" '^round-trip' 0
expect "exits with status 1 when nothing was received (got $RC)" rc_is 1
end

# ------------------------------------------------------------- option -v ----
section "Option -v"

for args in "-v localhost" "localhost -v"; do
	# shellcheck disable=SC2086
	run ping "$BIN" $args
	begin "ping $args"
	expect "exits with status 0 (got $RC)" rc_is 0
	expect "header is 'PING localhost (127.0.0.1): 56 data bytes, id 0xNNNN = N'" \
		first_line "$OUT" "$(re_header_v localhost 127.0.0.1)"
	expect "hex and decimal id are the same number" id_consistent
	expect "reply lines have the normal format" count_between "$OUT" "$(re_reply 127.0.0.1)" 1 100
	expect "statistics are printed" has "$OUT" "$re_stats"
	expect "round-trip line is printed" has "$OUT" "$re_rtt"
	end
done

# ------------------------------------------------------------- option -? ----
section "Option -?"

for args in "-?" "-? localhost" "-v -?"; do
	# shellcheck disable=SC2086
	run quick "$BIN" $args
	begin "ping $args"
	expect "exits by itself with status 0 (got $RC)" rc_is 0
	expect "prints 'Usage: ... [OPTION...] HOST ...' on stdout" has "$OUT" '^Usage: .*\[OPTION\.\.\.\] HOST \.\.\.'
	expect "help describes the program" has "$OUT" 'Send ICMP ECHO_REQUEST packets to network hosts'
	expect "help documents -v" has "$OUT" '^ +-v, --verbose'
	expect "help documents -?" has "$OUT" '^ +-\?, --help'
	expect "no packet is sent" count_is "$OUT" '^PING ' 0
	expect "nothing written on stderr" empty "$ERR"
	end
done

# ------------------------------------------------------- error handling -----
section "Error handling"

run quick "$BIN"
begin "no argument"
expect "exits with status 64 (EX_USAGE) (got $RC)" rc_is 64
expect "stderr says 'missing host operand'" has "$ERR" ': missing host operand$'
expect "stderr suggests '--help'" has "$ERR" "^Try '.*ping --help'( or '.*ping --usage')? for more information\\.$"
expect "nothing written on stdout" empty "$OUT"
end

run quick "$BIN" -v
begin "-v without host"
expect "exits with status 64 (got $RC)" rc_is 64
expect "stderr says 'missing host operand'" has "$ERR" ': missing host operand$'
end

run quick "$BIN" -z localhost
begin "invalid option -z"
expect "exits with status 64 (got $RC)" rc_is 64
expect "stderr says \"invalid option -- 'z'\"" has "$ERR" ": invalid option -- 'z'$"
expect "stderr suggests '--help'" has "$ERR" "^Try '.*ping --help'( or '.*ping --usage')? for more information\\.$"
expect "no packet is sent" count_is "$OUT" '^PING ' 0
end

for host in "nonexistent.invalid" "999.999.999.999" "not a host"; do
	run quick "$BIN" "$host"
	begin "unknown host '$host'"
	expect "exits with status 1 (got $RC)" rc_is 1
	expect "stderr says 'unknown host'" has "$ERR" ': unknown host$'
	expect "nothing written on stdout" empty "$OUT"
	end
done

run quick "$BIN" ""
begin "empty host string"
expect "exits by itself with an error status (got $RC)" bash -c "[ $RC -ne 0 ] && [ $RC -lt 124 ]"
expect "prints an error on stderr" has "$ERR" '.'
end

# --------------------------------------------------- reference comparison ---
if [ -n "$REF" ]; then
	section "Comparison with reference: $REF"

	BIN_NAME=$(basename "$BIN")
	REF_NAME=$(basename "$REF")
	# Mask values that legitimately change between runs
	normalize() {
		sed -E \
			-e "s#^([^ :]*/)?($BIN_NAME|$REF_NAME):#PROG:#" \
			-e "s/'[^' ]*($BIN_NAME|$REF_NAME) /'PROG /g" \
			-e "s/^Usage: [^ ]+/Usage: PROG/" \
			-e "s/ or 'PROG --usage'//" \
			-e 's/id 0x[0-9a-f]+ = [0-9]+/id ID/' \
			-e 's/ttl=[0-9]+/ttl=T/; s/time=[0-9.]+ ms/time=T ms/' \
			-e 's/= [0-9.]+\/[0-9.]+\/[0-9.]+\/[0-9.]+ ms/= R ms/' \
			-e 's/^[0-9]+ packets transmitted, [0-9]+ packets received/N packets transmitted, N packets received/' \
			"$1"
	}

	# Help lines the mandatory part must share with the reference: the usage
	# line, the description, the section title, and the -v and -? options only
	re_help_kept='^(Usage: |Send ICMP ECHO_REQUEST| Options valid for all request types:$| +-v, --verbose | +-\?, --help )'

	compare() {  # compare <mode> <args...>
		# mode "help": run like "quick", then compare only the $re_help_kept lines
		local mode="$1" run_mode="$1"; shift
		[ "$mode" = "help" ] && run_mode=quick
		run "$run_mode" "$BIN" "$@"; normalize "$OUT" >"$TMP/b.out"; normalize "$ERR" >"$TMP/b.err"; local rc_b=$RC
		run "$run_mode" "$REF" "$@"; normalize "$OUT" >"$TMP/r.out"; normalize "$ERR" >"$TMP/r.err"; local rc_r=$RC
		# number of reply lines can differ by one because of timing: keep the common part
		if [ "$mode" = "ping" ]; then
			for f in b r; do grep -v ' bytes from ' "$TMP/$f.out" >"$TMP/$f.tmp"; mv "$TMP/$f.tmp" "$TMP/$f.out"; done
		fi
		if [ "$mode" = "help" ]; then
			for f in b r; do grep -E -- "$re_help_kept" "$TMP/$f.out" >"$TMP/$f.tmp"; mv "$TMP/$f.tmp" "$TMP/$f.out"; done
		fi
		OUT="$TMP/b.out"; ERR="$TMP/b.err"; RC=$rc_b
		begin "same output as reference: ping $*"
		expect "same exit status (binary $rc_b, reference $rc_r)" [ "$rc_b" -eq "$rc_r" ]
		expect "same stdout" cmp -s "$TMP/b.out" "$TMP/r.out"
		expect "same stderr" cmp -s "$TMP/b.err" "$TMP/r.err"
		end
		if [ "$CUR_OK" -eq 0 ]; then
			diff -u --label reference --label binary "$TMP/r.out" "$TMP/b.out" | sed 's/^/        /'
			diff -u --label reference --label binary "$TMP/r.err" "$TMP/b.err" | sed 's/^/        /'
		fi
	}

	compare ping localhost
	compare ping 127.0.0.1
	compare ping -v localhost
	compare ping 192.0.2.1
	compare help -?
	compare quick
	compare quick -z localhost
	compare quick nonexistent.invalid
fi

# --------------------------------------------------------------- summary ----
TOTAL=$((PASS + FAIL))
printf "\n${BOLD}Result:${RESET} "
if [ "$FAIL" -eq 0 ]; then
	printf "${GREEN}${BOLD}%d/%d tests passed${RESET}" "$PASS" "$TOTAL"
else
	printf "${RED}${BOLD}%d/%d tests failed${RESET}" "$FAIL" "$TOTAL"
fi
[ "$SKIP" -gt 0 ] && printf " ${YELLOW}(%d skipped)${RESET}" "$SKIP"
printf "\n"

[ "$FAIL" -eq 0 ]

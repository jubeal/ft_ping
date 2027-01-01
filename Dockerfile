# Test environment for ft_ping, matching the subject:
#   "You have to be in a VM with a Linux kernel > 3.14.
#    Note that grading was designed on a Debian 7.0 stable."
#
# - Userland: Debian 7 (wheezy): its gcc 4.7, glibc 2.13 and headers.
# - Kernel: a container uses the host's kernel, so the host must run Linux
#   > 3.14 (checked when the container starts, see the end of this file).
# - Reference: inetutils 2.0 ping installed as /usr/local/bin/ping, the path
#   mandatory_test.sh uses by default.
#
# Built and started by `make`; `make start` opens a shell in it.

FROM debian:wheezy

# Wheezy is end-of-life: its packages only remain on archive.debian.org, whose
# release files expired long ago (hence Check-Valid-Until=false). The security
# archive is needed too: the image's libc comes from its updates.
# Their signing keys have expired too, so apt can't verify the packages
# (hence --force-yes): acceptable for a local test container only.
# netbase provides /etc/protocols: ping looks "icmp" up in it.
RUN echo 'deb http://archive.debian.org/debian wheezy main' > /etc/apt/sources.list \
	&& echo 'deb http://archive.debian.org/debian-security wheezy/updates main' >> /etc/apt/sources.list \
	&& echo 'Acquire::Check-Valid-Until "false";' > /etc/apt/apt.conf.d/99archive \
	&& apt-get update \
	&& apt-get install -y --force-yes --no-install-recommends \
		build-essential xz-utils netbase libcap2-bin procps tcpdump \
	&& rm -rf /var/lib/apt/lists/*

# Reference ping: GNU inetutils 2.0, built from the GNU release tarball.
# Docker downloads it (wheezy's own TLS stack is too old for ftp.gnu.org) and
# checks its SHA-256.
ADD --checksum=sha256:e573d566e55393940099862e7f8994164a0ed12f5a86c3345380842bdc124722 \
	https://ftp.gnu.org/gnu/inetutils/inetutils-2.0.tar.xz /tmp/inetutils-2.0.tar.xz
RUN cd /tmp \
	&& tar xf inetutils-2.0.tar.xz \
	&& cd inetutils-2.0 \
	&& ./configure --prefix=/usr/local --disable-servers --disable-clients --enable-ping \
	&& make \
	&& install -m 4755 ping/ping /usr/local/bin/ping \
	&& cd / && rm -rf /tmp/inetutils-2.0 /tmp/inetutils-2.0.tar.xz \
	&& /usr/local/bin/ping --version | head -n1

# Tells the Makefile it runs inside the container: build directly there.
ENV IN_DOCKER=1

# The project folder is mounted here by `make`.
WORKDIR /ft_ping

# Refuse to start on a kernel older than the subject allows, then stay up so
# `make start` can open shells in the container.
CMD ["sh", "-c", "v=$(uname -r | cut -d- -f1); major=${v%%.*}; rest=${v#*.}; minor=${rest%%.*}; if [ \"$major\" -lt 3 ] || { [ \"$major\" -eq 3 ] && [ \"$minor\" -le 14 ]; }; then echo \"kernel $v: the subject requires Linux > 3.14\" >&2; exit 1; fi; exec sleep infinity"]

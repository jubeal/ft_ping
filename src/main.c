#include "main.h"

/*
** Returns the index of the flag `arg` names (short or long), or -1 if it
** names none.
*/
static int find_flag(const char *arg)
{
	int f;

	f = 0;
	while (f < FLAG_COUNT)
	{
		if (strcmp(arg, g_flags[f].short_name) == 0 ||
				strcmp(arg, g_flags[f].long_name) == 0)
			return (f);
		f++;
	}
	return (-1);
}

/*
** Prints the inetutils message for an unknown option:
**   --zzz -> ft_ping: unrecognized option '--zzz'
**   -z    -> ft_ping: invalid option -- 'z'
*/
static void print_invalid_flag(const char *arg)
{
	if (arg[1] == '-')
		fprintf(stderr, MSG_UNRECOGNIZED_OPTION, arg);
	else
		fprintf(stderr, MSG_INVALID_OPTION, arg[1]);
}

/*
** Fills `flags` (FLAG_COUNT entries): flags[i] is set to 1 if flag i is one of
** the arguments, under its short or its long name, 0 otherwise.
** Any other argument starting with '-' is an invalid option: scanning stops
** there, like ping, so only the flags before it are set.
** Returns the index in argv of the invalid option, or 0 if there is none.
*/
static int has_any_flag(int argc, char **argv, int flags[FLAG_COUNT])
{
	int i;
	int f;

	f = 0;
	while (f < FLAG_COUNT)
		flags[f++] = 0;
	i = 1;
	while (i < argc)
	{
		// "-" alone is not an option: like ping, treat it as a host.
		if (argv[i][0] == '-' && argv[i][1] != '\0')
		{
			f = find_flag(argv[i]);
			if (f == -1)
				return (i);
			flags[f] = 1;
		}
		i++;
	}
	return (0);
}

/*
** Returns the first argument that is a host, or NULL if there is none.
*/
static char *get_host(int argc, char **argv)
{
	int i;

	i = 1;
	while (i < argc)
	{
		// Anything but an option is the host: "-" alone included.
		if (argv[i][0] != '-' || argv[i][1] == '\0')
			return (argv[i]);
		i++;
	}
	return (NULL);
}

int main(int argc, char **argv)
{
	int flags[FLAG_COUNT];
	int invalid;
	char *host;

	invalid = has_any_flag(argc, argv, flags);
	// A help flag before the invalid option still wins, as with ping.
	if (flags[FLAG_HELP])
	{
		printf("%s", MSG_HELP);
		return (0);
	}
	if (invalid)
	{
		print_invalid_flag(argv[invalid]);
		return (EX_USAGE);
	}

	host = get_host(argc, argv);
	if (!host)
	{
		fprintf(stderr, "%s", MSG_MISSING_HOST);
		return (EX_USAGE);
	}

	return (ft_ping(host, flags));
}

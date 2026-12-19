/******************************************************************************

	ps2_cdrom_case.c

	PS2: lecture depuis un disque (cdrom0:) avec des noms ISO9660 en majuscules.

	Les noms de fichiers d'un disque ISO9660 sont ecrits en MAJUSCULES, et le
	BIOS de la PS2 compare les noms en respectant la casse. Le code de NJEMU
	demande "lang/en.lng", "roms/xxx.zip", etc. en minuscules, ce qui echoue
	sur un disque.

	Ce fichier intercepte (option du lien --wrap) fopen/open/stat/mkdir/opendir.
	Si le chemin est sur cdrom0: (ou relatif alors que le repertoire courant est
	sur cdrom0:), tout ce qui suit "cdrom0:" est mis en majuscules.
	Les autres chemins (mass:, hdd0:, mc0:, ...) ne sont jamais modifies.

******************************************************************************/

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>

#define CDROM_PREFIX      "cdrom0:"
#define CDROM_PREFIX_LEN  7
#define CDFIX_MAX_LOGS    200

extern FILE *__real_fopen(const char *path, const char *mode);
extern int   __real_open(const char *path, int flags, ...);
extern int   __real_stat(const char *path, struct stat *st);
extern int   __real_mkdir(const char *path, mode_t mode);
extern DIR  *__real_opendir(const char *path);

static int cwd_state = -1;          /* -1 = pas encore teste, 0 = non, 1 = oui */
static int log_budget = CDFIX_MAX_LOGS;

/* Vrai si le repertoire courant est sur le disque (cdrom0:). */
static int cwd_is_cdrom(void)
{
	if (cwd_state < 0)
	{
		char cwd[PATH_MAX];

		cwd[0] = '\0';
		cwd_state = 0;
		if (getcwd(cwd, sizeof(cwd)) != NULL
			&& strncmp(cwd, CDROM_PREFIX, CDROM_PREFIX_LEN) == 0)
			cwd_state = 1;
		printf("[cdfix] cwd=[%s] cdrom=%d\n", cwd, cwd_state);
	}
	return cwd_state;
}

/* Renvoie le chemin corrige (dans out) ou le chemin d'origine s'il n'y a rien a faire. */
static const char *cdrom_fix_case(const char *path, char *out, size_t out_size)
{
	size_t i, n, start;

	if (path == NULL)
		return path;

	if (strncmp(path, CDROM_PREFIX, CDROM_PREFIX_LEN) == 0)
		start = CDROM_PREFIX_LEN;
	else if (strchr(path, ':') == NULL && cwd_is_cdrom())
		start = 0;
	else
		return path;

	n = strlen(path);
	if (n + 1 > out_size)
		return path;

	for (i = 0; i < n; i++)
	{
		char c = path[i];

		if (i >= start && c >= 'a' && c <= 'z')
			c = (char)(c - 'a' + 'A');
		out[i] = c;
	}
	out[n] = '\0';

	if (log_budget > 0 && strcmp(path, out) != 0)
	{
		log_budget--;
		printf("[cdfix] %s -> %s\n", path, out);
	}
	return out;
}

FILE *__wrap_fopen(const char *path, const char *mode)
{
	char buf[PATH_MAX];

	return __real_fopen(cdrom_fix_case(path, buf, sizeof(buf)), mode);
}

int __wrap_open(const char *path, int flags, ...)
{
	char buf[PATH_MAX];
	int mode = 0;

	if (flags & O_CREAT)
	{
		va_list ap;

		va_start(ap, flags);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	return __real_open(cdrom_fix_case(path, buf, sizeof(buf)), flags, mode);
}

int __wrap_stat(const char *path, struct stat *st)
{
	char buf[PATH_MAX];

	return __real_stat(cdrom_fix_case(path, buf, sizeof(buf)), st);
}

int __wrap_mkdir(const char *path, mode_t mode)
{
	char buf[PATH_MAX];

	return __real_mkdir(cdrom_fix_case(path, buf, sizeof(buf)), mode);
}

DIR *__wrap_opendir(const char *path)
{
	char buf[PATH_MAX];

	return __real_opendir(cdrom_fix_case(path, buf, sizeof(buf)));
}

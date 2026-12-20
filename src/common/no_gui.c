/******************************************************************************

	ui.c

	User Interface Processing

******************************************************************************/

#include "emucfg.h"
#include "common/emulator_runtime.h"
#include "common/path_utils.h"
#include "common/runtime_paths.h"
#include "common/ui_defs.h"
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#if (EMU_SYSTEM == NCDZ)
#include <strings.h>
#include "common/mp3.h"
#include "ncdz/resource_source.h"
#endif

#if (EMU_SYSTEM == MVS)
extern int neogeo_bios;   /* defini dans le code MVS */
#endif

int cheat_num = 0;
gamecheat_t* gamecheat[MAX_CHEATS];

void msg_printf(const char *text, ...) {
	// Let's use directly printf instead
	va_list args;
    va_start(args, text);

    vprintf(text, args);  // Use vprintf to handle variable arguments

    va_end(args);
}

void show_progress(const char *text)
{
	printf("show_progress: %s\n", text);
}

void init_progress(int total, const char *text)
{
	(void)total;
	(void)text;
}

void update_progress(void)
{
}

void showmenu(void)
{
}

int draw_battery_status(int draw) {
	(void)draw;
	return 0;	
}

void msg_screen_clear(void) {

}

void show_exit_screen(void) {

}

void load_background(int number)
{
	(void)number;

}

int ui_show_popup(int draw) {
	(void)draw;
	return 0;
}

#if (EMU_SYSTEM == NCDZ)
/* Ouvre le jeu NCDZ : ZIP si le nom finit par .zip, sinon dossier. */
static int ncdz_try_open(const char *dir)
{
	const char *ext;

	resource_source_close(&ncdz_game_source);
	ext = strrchr(dir, '.');
	if (ext != NULL && strcasecmp(ext, ".zip") == 0)
		return resource_source_open_zip(&ncdz_game_source, dir) ? 1 : 0;
	return resource_source_open_directory(&ncdz_game_source, dir) ? 1 : 0;
}
#endif

void file_browser(void) {
	Loop = LOOP_EXEC;
	if (!path_format(game_dir, sizeof(game_dir), "%sroms", launchDir))
		return;
#if (EMU_SYSTEM == MVS)
	if (!path_format(processed_dir, sizeof(processed_dir), "%sprocessed", launchDir))
		return;
#if USE_CACHE
	if (!path_format(cache_dir, sizeof(cache_dir), "%scache", launchDir))
		return;
#endif
#elif USE_CACHE
	if (!path_format(cache_dir, sizeof(cache_dir), "%scache", launchDir))
		return;
#endif
	// Get the game name from a file called game_name.ini
	{
		char path[PATH_MAX];
		int fd;

		if (!path_format(path, sizeof(path), "%sgame_name.ini", launchDir))
			return;
		fd = open(path, O_RDONLY);
		if (fd >= 0) {
			ssize_t n = read(fd, game_name, sizeof(game_name) - 1);
			if (n > 0) {
				game_name[n] = '\0';
				char *nl = strchr(game_name, '\n');
				if (nl) *nl = '\0';
				char *cr = strchr(game_name, '\r');
				if (cr) *cr = '\0';
			}
			close(fd);
		}
	}
#if (EMU_SYSTEM == NCDZ)
	{
		char fallback_dir[PATH_MAX];
		char primary_dir[PATH_MAX];
		const char *chosen = NULL;
		const char *ext;
		char *slash;

		/* Chemin classique : <launchDir>roms/<jeu> */
		if (!path_format(fallback_dir, sizeof(fallback_dir), "%s/%s", game_dir, game_name))
			return;

		/* Sur un disque PS2, le BIOS (cdrom0:) ne sait pas lister un
		 * dossier : on passe par le pilote cdfs: pour le dossier du jeu. */
		if (strncasecmp(launchDir, "cdrom0:", 7) == 0)
		{
			if (!path_format(primary_dir, sizeof(primary_dir), "cdfs:/roms/%s", game_name))
				return;
		}
		else
		{
			strcpy(primary_dir, fallback_dir);
		}

		printf("NCDZ: jeu '%s' essai 1: %s\n", game_name, primary_dir);
		if (ncdz_try_open(primary_dir))
		{
			chosen = primary_dir;
		}
		else if (strcmp(primary_dir, fallback_dir) != 0)
		{
			printf("NCDZ: echec, essai 2: %s\n", fallback_dir);
			if (ncdz_try_open(fallback_dir))
				chosen = fallback_dir;
		}

		if (chosen == NULL)
		{
			printf("NCDZ: impossible d'ouvrir le jeu '%s'\n", game_name);
			return;
		}
		printf("NCDZ: jeu ouvert: %s\n", chosen);

		if (!path_format(game_dir, sizeof(game_dir), "%s", chosen))
			return;

		ext = strrchr(game_dir, '.');
		if (ext != NULL && strcasecmp(ext, ".zip") == 0)
		{
			strcpy(mp3_dir, game_dir);
			slash = strrchr(mp3_dir, '/');
			if (slash != NULL)
				strcpy(slash + 1, "mp3");
		}
		else
		{
			if (!path_format(mp3_dir, sizeof(mp3_dir), "%s/mp3", game_dir))
				return;
		}
	}
#endif
#if (EMU_SYSTEM == MVS)
	/* Boot disque : njemu.ini ne peut pas etre ecrit, donc on ne montre
	 * jamais le menu BIOS. 0 = Europe MVS (Ver. 2), present dans neogeo.zip. */
	neogeo_bios = 0;
#endif
	emu_main();
#if (EMU_SYSTEM == NCDZ)
	resource_source_close(&ncdz_game_source);
#endif
}

void show_background(void) {

}

void ui_popup_reset(void) {

}

void draw_dialog(int sx, int sy, int ex, int ey) {
	(void)sx; (void)sy; (void)ex; (void)ey;

}

int save_png(const char *path) {
	(void)path;
	return 0;
}

void msg_screen_init(int wallpaper, int icon, const char *title) {
	(void)wallpaper; (void)icon; (void)title;

}

void draw_scrollbar(int sx, int sy, int ex, int ey, int disp_lines, int total_lines, int current_line) {
	(void)sx; (void)sy; (void)ex; (void)ey; (void)disp_lines; (void)total_lines; (void)current_line;

}

void ui_popup(const char *text, ...) {
	(void)text;

}

int help(int number) {
	(void)number;
	return 0;
}

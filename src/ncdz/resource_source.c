/******************************************************************************
 *
 *    resource_source.c
 *
 *    Explicit NCDZ directory or ZIP resource source
 *
 ******************************************************************************/

#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ncdz/resource_source.h"

resource_source_t ncdz_game_source;

bool resource_source_open_directory(resource_source_t *source, const char *path)
{
    struct stat st;
    int length;

    if (source == NULL || path == NULL || source->type != RESOURCE_SOURCE_NONE)
        return false;

    if (stat(path, &st) == 0)
    {
        /* Les pilotes PS2 (cdrom0:, cdfs:) ne remplissent pas toujours
         * S_IFDIR : on refuse seulement ce qui est clairement un fichier. */
        if (S_ISREG(st.st_mode))
        {
            printf("NCDZ: %s est un fichier, pas un dossier\n", path);
            return false;
        }
    }
    else
    {
        DIR *dir = opendir(path);

        if (dir == NULL)
        {
            printf("NCDZ: dossier introuvable: %s\n", path);
            return false;
        }
        closedir(dir);
    }

    length = snprintf(source->backend.directory,
                      sizeof(source->backend.directory),
                      "%s", path);
    if (length < 0 || (size_t)length >= sizeof(source->backend.directory))
    {
        memset(source, 0, sizeof(*source));
        return false;
    }

    source->type = RESOURCE_SOURCE_DIRECTORY;
    return true;
}

bool resource_source_open_zip(resource_source_t *source, const char *path)
{
    if (source == NULL || path == NULL || source->type != RESOURCE_SOURCE_NONE)
        return false;

    if (!zip_archive_open(&source->backend.zip, path))
    {
        memset(source, 0, sizeof(*source));
        return false;
    }

    source->type = RESOURCE_SOURCE_ZIP;
    return true;
}

void resource_source_close(resource_source_t *source)
{
    if (source == NULL)
        return;

    if (source->type == RESOURCE_SOURCE_ZIP)
        zip_archive_close(&source->backend.zip);

    memset(source, 0, sizeof(*source));
}

bool resource_source_stat(resource_source_t *source,
                          const char *name,
                          resource_file_info_t *info)
{
    if (source == NULL || name == NULL || info == NULL)
        return false;

    if (source->type == RESOURCE_SOURCE_DIRECTORY)
    {
        char path[PATH_MAX];
        struct stat st;
        int length = snprintf(path, sizeof(path), "%s/%s",
                              source->backend.directory, name);

        if (length < 0 || (size_t)length >= sizeof(path))
            return false;

        if (stat(path, &st) == 0 && (S_ISREG(st.st_mode) || st.st_size > 0))
        {
            /* Pilotes PS2 : S_IFREG peut manquer, mais la taille est fournie. */
            info->size = (uint64_t)st.st_size;
            return true;
        }
        else
        {
            /* Dernier recours : ouvrir le fichier et mesurer sa taille. */
            int fd = open(path, O_RDONLY, 0777);
            off_t end;

            if (fd < 0)
                return false;

            end = lseek(fd, 0, SEEK_END);
            close(fd);
            if (end < 0)
                return false;

            info->size = (uint64_t)end;
            return true;
        }
    }

    if (source->type == RESOURCE_SOURCE_ZIP)
    {
        zip_entry_info_t zip_info;

        if (!zip_archive_stat(&source->backend.zip, name, &zip_info))
            return false;

        info->size = zip_info.size;
        return true;
    }

    return false;
}

bool resource_file_open(resource_source_t *source,
                        const char *name,
                        resource_file_t *file)
{
    if (source == NULL || name == NULL || file == NULL ||
        file->type != RESOURCE_SOURCE_NONE)
        return false;

    if (source->type == RESOURCE_SOURCE_DIRECTORY)
    {
        char path[PATH_MAX];
        int length = snprintf(path, sizeof(path), "%s/%s",
                              source->backend.directory, name);
        int fd;

        if (length < 0 || (size_t)length >= sizeof(path))
            return false;

        fd = open(path, O_RDONLY, 0777);
        if (fd < 0)
            return false;

        file->type = RESOURCE_SOURCE_DIRECTORY;
        file->backend.fd = fd;
        return true;
    }

    if (source->type == RESOURCE_SOURCE_ZIP)
    {
        if (!zip_entry_open(&source->backend.zip, name, &file->backend.zip))
            return false;

        file->type = RESOURCE_SOURCE_ZIP;
        return true;
    }

    return false;
}

size_t resource_file_read(resource_file_t *file, void *dst, size_t size)
{
    if (file == NULL || dst == NULL || size == 0)
        return 0;

    if (file->type == RESOURCE_SOURCE_DIRECTORY)
    {
        /* Les pilotes PS2 peuvent renvoyer des lectures partielles :
         * on boucle jusqu'a obtenir la taille demandee ou la fin du fichier. */
        size_t total = 0;
        static unsigned char bounce[2048];

        while (total < size)
        {
            size_t remaining = size - total;
            ssize_t result;

            if (remaining >= 2048)
            {
                /* Partie alignee : lecture directe, multiple de 2048. */
                result = read(file->backend.fd, (char *)dst + total,
                              remaining & ~(size_t)2047);
                if (result <= 0)
                    break;
                total += (size_t)result;
            }
            else
            {
                /* Fin non alignee : cdfs refuse les lectures qui ne sont pas
                 * un multiple de 2048. On lit un secteur complet puis on
                 * repositionne le fichier juste apres les octets utilises. */
                size_t use;

                result = read(file->backend.fd, bounce, sizeof(bounce));
                if (result <= 0)
                    break;
                use = (size_t)result < remaining ? (size_t)result : remaining;
                memcpy((char *)dst + total, bounce, use);
                total += use;
                if ((size_t)result > use)
                    lseek(file->backend.fd, -(off_t)((size_t)result - use), SEEK_CUR);
                break;
            }
        }
        return total;
    }

    if (file->type == RESOURCE_SOURCE_ZIP)
        return zip_entry_read(&file->backend.zip, dst, size);

    return 0;
}

bool resource_file_close(resource_file_t *file)
{
    bool ok = true;

    if (file == NULL)
        return false;

    if (file->type == RESOURCE_SOURCE_DIRECTORY)
        /* Le pilote cdfs peut renvoyer une valeur non nulle a la fermeture. */
        (void)close(file->backend.fd);
    else if (file->type == RESOURCE_SOURCE_ZIP)
        ok = zip_entry_close(&file->backend.zip);

    memset(file, 0, sizeof(*file));
    return ok;
}

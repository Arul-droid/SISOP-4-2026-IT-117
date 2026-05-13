#define FUSE_USE_VERSION 28

#include <fuse.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <limits.h>

/*
 * kenz_rescue.c
 * FUSE filesystem: passthrough untuk 1.txt-7.txt dari source_dir,
 * plus file virtual "tujuan.txt" yang isinya digabung on-the-fly
 * dari semua fragmen KOORD: di setiap file.
 *
 * Usage: ./kenz_rescue <source_directory> <mount_directory>
 */

static char source_dir[PATH_MAX];

/* ------------------------------------------------------------------ */
/* Helper: bangun full path ke source */
static void build_path(char fpath[PATH_MAX], const char *path)
{
    size_t slen = strlen(source_dir);
    size_t plen = strlen(path);
    if (slen + plen >= PATH_MAX) return;
    memcpy(fpath, source_dir, slen);
    memcpy(fpath + slen, path, plen + 1);
}

/* ------------------------------------------------------------------ */
/* Helper: baca semua fragmen KOORD: dari 1.txt..7.txt
 * dan gabungkan. Hasilnya malloc'd, caller harus free().
 * Format output: "Tujuan Mas Amba: <gabungan>\n"
 */
static char *build_tujuan_content(void)
{
    char combined[8192] = {0};
    int first = 1;

    for (int i = 1; i <= 7; i++) {
        /* Bangun path tanpa snprintf agar tidak ada -Wformat-truncation */
        char fpath[PATH_MAX];
        size_t slen = strlen(source_dir);
        if (slen + 7 >= PATH_MAX) continue;
        memcpy(fpath, source_dir, slen);
        fpath[slen]     = '/';
        fpath[slen + 1] = (char)('0' + i);
        fpath[slen + 2] = '.';
        fpath[slen + 3] = 't';
        fpath[slen + 4] = 'x';
        fpath[slen + 5] = 't';
        fpath[slen + 6] = '\0';

        FILE *f = fopen(fpath, "r");
        if (!f) continue;

        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "KOORD: ", 7) == 0) {
                char *frag = line + 7;
                size_t len = strlen(frag);
                while (len > 0 && (frag[len-1] == '\n' || frag[len-1] == '\r'))
                    frag[--len] = '\0';

                if (!first) strncat(combined, ", ", sizeof(combined) - strlen(combined) - 1);
                strncat(combined, frag, sizeof(combined) - strlen(combined) - 1);
                first = 0;
                break;
            }
        }
        fclose(f);
    }

    /* Alokasi result secara eksak agar tidak ada truncation */
    size_t rlen = strlen("Tujuan Mas Amba: ") + strlen(combined) + 2;
    char *result = malloc(rlen);
    if (!result) return NULL;
    strcpy(result, "Tujuan Mas Amba: ");
    strcat(result, combined);
    strcat(result, "\n");
    return result;
}

/* ------------------------------------------------------------------ */
/* FUSE: getattr */
static int kenz_getattr(const char *path, struct stat *stbuf)
{
    memset(stbuf, 0, sizeof(struct stat));

    if (strcmp(path, "/") == 0) {
        char fpath[PATH_MAX];
        build_path(fpath, path);
        if (lstat(fpath, stbuf) == -1) return -errno;
        return 0;
    }

    if (strcmp(path, "/tujuan.txt") == 0) {
        char *content = build_tujuan_content();
        size_t sz = content ? strlen(content) : 0;
        free(content);
        stbuf->st_mode  = S_IFREG | 0444;
        stbuf->st_nlink = 1;
        stbuf->st_size  = (off_t)sz;
        stbuf->st_uid   = 0;
        stbuf->st_gid   = 0;
        stbuf->st_atime = 0;
        stbuf->st_mtime = 0;
        stbuf->st_ctime = 0;
        return 0;
    }

    char fpath[PATH_MAX];
    build_path(fpath, path);
    if (lstat(fpath, stbuf) == -1) return -errno;
    return 0;
}

/* ------------------------------------------------------------------ */
/* FUSE: readdir */
static int kenz_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                         off_t offset, struct fuse_file_info *fi)
{
    (void) offset;
    (void) fi;

    if (strcmp(path, "/") == 0) {
        DIR *dp = opendir(source_dir);
        if (!dp) return -errno;
        struct dirent *de;
        while ((de = readdir(dp)) != NULL) {
            struct stat st;
            memset(&st, 0, sizeof(st));
            st.st_ino  = de->d_ino;
            st.st_mode = de->d_type << 12;
            if (filler(buf, de->d_name, &st, 0)) break;
        }
        closedir(dp);
        /* Tambah entry virtual tujuan.txt */
        struct stat vst;
        memset(&vst, 0, sizeof(vst));
        vst.st_mode = S_IFREG | 0444;
        filler(buf, "tujuan.txt", &vst, 0);
    } else {
        char fpath[PATH_MAX];
        build_path(fpath, path);
        DIR *dp = opendir(fpath);
        if (!dp) return -errno;
        struct dirent *de;
        while ((de = readdir(dp)) != NULL) {
            struct stat st;
            memset(&st, 0, sizeof(st));
            st.st_ino  = de->d_ino;
            st.st_mode = de->d_type << 12;
            if (filler(buf, de->d_name, &st, 0)) break;
        }
        closedir(dp);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* FUSE: open */
static int kenz_open(const char *path, struct fuse_file_info *fi)
{
    if (strcmp(path, "/tujuan.txt") == 0) {
        if ((fi->flags & O_ACCMODE) != O_RDONLY) return -EACCES;
        return 0;
    }
    char fpath[PATH_MAX];
    build_path(fpath, path);
    int fd = open(fpath, fi->flags);
    if (fd == -1) return -errno;
    close(fd);
    return 0;
}

/* ------------------------------------------------------------------ */
/* FUSE: read */
static int kenz_read(const char *path, char *buf, size_t size,
                      off_t offset, struct fuse_file_info *fi)
{
    (void) fi;

    if (strcmp(path, "/tujuan.txt") == 0) {
        char *content = build_tujuan_content();
        if (!content) return -ENOMEM;
        size_t len = strlen(content);
        int res = 0;
        if ((size_t)offset < len) {
            if (offset + (off_t)size > (off_t)len) size = len - (size_t)offset;
            memcpy(buf, content + offset, size);
            res = (int)size;
        }
        free(content);
        return res;
    }

    char fpath[PATH_MAX];
    build_path(fpath, path);
    int fd = open(fpath, O_RDONLY);
    if (fd == -1) return -errno;
    int res = (int)pread(fd, buf, size, offset);
    if (res == -1) res = -errno;
    close(fd);
    return res;
}

/* ------------------------------------------------------------------ */
static struct fuse_operations kenz_oper = {
    .getattr = kenz_getattr,
    .readdir = kenz_readdir,
    .open    = kenz_open,
    .read    = kenz_read,
};

/* ------------------------------------------------------------------ */
int main(int argc, char *argv[])
{
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <source_directory> <mount_directory>\n", argv[0]);
        return 1;
    }
    if (realpath(argv[1], source_dir) == NULL) {
        perror("realpath source_directory");
        return 1;
    }
    argv[1] = argv[2];
    argc--;
    umask(0);
    return fuse_main(argc, argv, &kenz_oper, NULL);
}
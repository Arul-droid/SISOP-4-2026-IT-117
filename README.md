# Soal 1 — Save Asisten Kenz

| Field  | Detail              |
|--------|---------------------|
| Nama   | Muhamad Nasrulhaq   |
| NRP    | 5027251117          |
| Kelas  | SISOP B             |

---

## Daftar Isi

- [Penjelasan Poin Soal](#penjelasan-poin-soal)
  - [Poin a — Ambil Arsip Amba Files](#poin-a--ambil-arsip-amba-files)
  - [Poin b — FUSE Passthrough](#poin-b--fuse-passthrough)
  - [Poin c — File Virtual tujuan.txt](#poin-c--file-virtual-tuujantxt)
  - [Poin d — Temukan Koordinat Ritual](#poin-d--temukan-koordinat-ritual)
- [Edge Case & Error Handling](#edge-case--error-handling)
- [Penjelasan Kode](#penjelasan-kode)
  - [Poin a — Unzip & Hapus ZIP](#poin-a--unzip--hapus-zip)
  - [Poin b — Implementasi FUSE Passthrough](#poin-b--implementasi-fuse-passthrough)
  - [Poin c — File Virtual di readdir & getattr](#poin-c--file-virtual-di-readdir--getattr)
  - [Poin d — Konten tujuan.txt On-the-Fly](#poin-d--konten-tuujantxt-on-the-fly)
  - [Edge Case — Path Overflow](#edge-case--path-overflow)
  - [Edge Case — malloc Gagal](#edge-case--malloc-gagal)
  - [Edge Case — File Tidak Bisa Dibuka](#edge-case--file-tidak-bisa-dibuka)
  - [Edge Case — tujuan.txt Tidak Bisa Ditulis](#edge-case--tuujantxt-tidak-bisa-ditulis)
- [Dokumentasi Screenshot](#dokumentasi-screenshot)

---

## Penjelasan Poin Soal

### Poin a — Ambil Arsip Amba Files

> Ambil arsip Amba Files dari Flashdisk. Setelah selesai unzip, **file zip wajib dihapus**. Hasil akhir harus berupa folder `amba_files/` berisi `1.txt` sampai `7.txt`, tanpa sisa zip di working directory.

→ Download file zip dari sumber, ekstrak isinya ke folder `amba_files/`, lalu hapus file zip agar tidak meninggalkan jejak di working directory.

---

### Poin b — FUSE Passthrough

> Buat program FUSE bahasa C bernama `kenz_rescue.c` yang menerima dua argumen: `<source_directory>` dan `<mount_directory>`. Saat program di-mount, ketujuh file `1.txt` sampai `7.txt` harus muncul di mount directory dengan isi sama persis dengan source — *passthrough* untuk callback `getattr`, `readdir`, `open`, dan `read`.

→ Program FUSE menerima `amba_files` sebagai source dan `mnt` sebagai mount point. Setiap operasi baca diteruskan langsung ke file asli di source directory tanpa modifikasi.

---

### Poin c — File Virtual tujuan.txt

> **Tambahkan satu file virtual** bernama `tujuan.txt` di root mount directory. File ini harus muncul di `ls mnt/`, ukurannya konsisten saat di-`stat`, tapi **tidak boleh punya kesamaan fisik** di `amba_files/`.

→ `tujuan.txt` tidak disimpan di disk. File ini hanya ada saat FUSE ter-mount — dibuat sepenuhnya di memori saat ada operasi `getattr`, `open`, atau `read` terhadapnya. `ls amba_files/` tetap hanya menampilkan tujuh file.

---

### Poin d — Temukan Koordinat Ritual

> Saat `cat mnt/tujuan.txt` dijalankan, isinya dibangkitkan *on-the-fly* dengan menggabungkan fragmen `KOORD: <...>` dari `1.txt` sampai `7.txt` (urut nama file). Formatnya `Tujuan Mas Amba: <gabungan_fragmen>` diakhiri tepat satu newline.

→ Setiap file `1.txt`–`7.txt` mengandung tepat satu baris diawali `KOORD: `. Program membaca ketujuhnya secara berurutan, mengambil fragmen setelah prefix, menggabungkannya dengan `, `, lalu memformat output akhir sebagai `Tujuan Mas Amba: <hasil>`.

---

## Edge Case & Error Handling

1. **Path terlalu panjang** — jika gabungan `source_dir` + path melebihi `PATH_MAX`, fungsi `build_path` diam-diam mengembalikan tanpa menulis ke buffer sehingga tidak terjadi buffer overflow.

2. **`realpath` gagal** — jika argumen `source_directory` tidak ditemukan atau tidak valid saat program dimulai, `realpath` mengembalikan `NULL`, program mencetak pesan error dan keluar dengan kode 1 sebelum FUSE sempat di-mount.

3. **Kurang dari 3 argumen** — jika pengguna menjalankan program tanpa `<source_directory>` atau `<mount_directory>`, program mencetak usage dan keluar sebelum menyentuh FUSE.

4. **`malloc` gagal untuk konten `tujuan.txt`** — jika alokasi memori di `build_tujuan_content` gagal, fungsi mengembalikan `NULL`; `kenz_read` mendeteksi ini dan mengembalikan `-ENOMEM` ke FUSE.

5. **File `N.txt` tidak bisa dibuka** — jika salah satu dari `1.txt`–`7.txt` tidak ada atau tidak bisa dibaca saat membangun konten `tujuan.txt`, file tersebut di-skip dengan `continue`; fragmen lain tetap digabung.

6. **`tujuan.txt` dibuka dengan mode write** — `kenz_open` menolak permintaan buka dengan mode selain `O_RDONLY` dan mengembalikan `-EACCES`, menjaga file virtual tetap read-only.

7. **`opendir` gagal di `kenz_readdir`** — jika source directory tidak bisa dibuka (misalnya permission dicabut setelah mount), fungsi mengembalikan `-errno` ke FUSE yang kemudian diteruskan ke user sebagai error.

8. **Read offset melebihi panjang konten `tujuan.txt`** — jika `offset >= len`, `kenz_read` mengembalikan `0` (EOF) tanpa menyentuh buffer, sesuai perilaku standar POSIX.

---

## Penjelasan Kode

### Poin a — Unzip & Hapus ZIP

> Ambil arsip Amba Files dari Flashdisk. Setelah selesai unzip, **file zip wajib dihapus**.

→ Dilakukan di shell, bukan di dalam program C. ZIP diekstrak dengan `unzip` lalu dihapus dengan `rm`.

```bash
unzip amba_files.zip
rm amba_files.zip
ls
# Output: amba_files/  kenz_rescue.c  mnt/
```

> Setelah `rm`, tidak ada sisa `.zip` di working directory. Folder `amba_files/` berisi `1.txt` sampai `7.txt`.

---

### Poin b — Implementasi FUSE Passthrough

> *Passthrough* untuk callback `getattr`, `readdir`, `open`, dan `read` — mount directory bertindak sebagai filesystem cermin yang hanya meneruskan operasi ke source.

→ Setiap callback membangun full path ke file asli menggunakan `build_path`, lalu memanggil syscall yang sesuai terhadap path tersebut.

```c
/* kenz_rescue.c */
static void build_path(char fpath[PATH_MAX], const char *path)
{
    size_t slen = strlen(source_dir);
    size_t plen = strlen(path);
    if (slen + plen >= PATH_MAX) return;
    memcpy(fpath, source_dir, slen);
    memcpy(fpath + slen, path, plen + 1);
}
```

> `build_path` menggabungkan `source_dir` (absolute path ke `amba_files/`) dengan path relatif FUSE seperti `/1.txt` menjadi path fisik `/abs/path/amba_files/1.txt`.

```c
/* kenz_rescue.c */
static int kenz_read(const char *path, char *buf, size_t size,
                      off_t offset, struct fuse_file_info *fi)
{
    (void) fi;

    if (strcmp(path, "/tujuan.txt") == 0) {
        /* ... virtual file handler ... */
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
```

> Untuk file passthrough, `kenz_read` membuka file fisik di source, membaca dengan `pread` sesuai offset yang diminta FUSE, lalu menutup file. Hasilnya identik byte-per-byte dengan isi file asli.

```c
/* kenz_rescue.c */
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
```

> `argv[1]` (source directory) dikonversi ke absolute path via `realpath` dan disimpan di global `source_dir`. Argumen kemudian digeser agar FUSE hanya melihat program name dan mount point, sesuai format yang diharapkan `fuse_main`.

---

### Poin c — File Virtual di readdir & getattr

> File virtual bernama `tujuan.txt` harus muncul di `ls mnt/`, ukurannya konsisten saat di-`stat`, tapi **tidak boleh punya kesamaan fisik** di `amba_files/`.

→ `tujuan.txt` diinjeksi secara manual ke daftar direktori di `kenz_readdir` dan atributnya dibangun dari nol di `kenz_getattr` tanpa menyentuh disk.

```c
/* kenz_rescue.c */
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
        /* ... subdirektori passthrough ... */
    }
    return 0;
}
```

> Setelah semua entry fisik dari `opendir(source_dir)` ditambahkan via `filler`, entry `tujuan.txt` diinjeksi secara manual dengan `st_mode = S_IFREG | 0444` (regular file, read-only). Tidak ada `opendir` atau `stat` ke disk untuk entry ini.

```c
/* kenz_rescue.c */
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
```

> `kenz_getattr` membangun konten lengkap untuk menghitung ukuran yang akurat, lalu mengisi `stbuf` secara manual. Timestamp di-set ke epoch (1970) karena tidak ada file fisik — persis seperti yang ditunjukkan di screenshot soal (`1970-01-01`).

---

### Poin d — Konten tujuan.txt On-the-Fly

> Isinya dibangkitkan *on-the-fly* dengan menggabungkan fragmen `KOORD: <...>` dari `1.txt` sampai `7.txt` (urut nama file). Formatnya `Tujuan Mas Amba: <gabungan_fragmen>` diakhiri tepat satu newline.

→ Fungsi `build_tujuan_content` dipanggil setiap kali ada `getattr` atau `read` terhadap `tujuan.txt`. Fungsi membuka tiap file secara berurutan, mencari baris `KOORD: `, mengambil fragmennya, lalu menggabungkan semuanya.

```c
/* kenz_rescue.c */
static char *build_tujuan_content(void)
{
    char combined[8192] = {0};
    int first = 1;

    for (int i = 1; i <= 7; i++) {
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

    size_t rlen = strlen("Tujuan Mas Amba: ") + strlen(combined) + 2;
    char *result = malloc(rlen);
    if (!result) return NULL;
    strcpy(result, "Tujuan Mas Amba: ");
    strcat(result, combined);
    strcat(result, "\n");
    return result;
}
```

> Loop membuka `1.txt` hingga `7.txt` secara berurutan. Setiap file dibaca baris per baris; saat ditemukan prefix `KOORD: `, fragmen setelah prefix diambil, trailing newline/carriage-return dihapus, lalu digabung ke `combined` dengan pemisah `, `. Hasil akhir di-`malloc` dengan ukuran eksak dan harus di-`free` oleh caller.

```c
/* kenz_rescue.c */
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
    /* ... passthrough ... */
}
```

> `kenz_read` untuk `tujuan.txt` memanggil `build_tujuan_content`, lalu menyalin potongan yang diminta (`offset` hingga `offset+size`) ke buffer FUSE. Ini memastikan `cat` maupun partial read bekerja dengan benar.

---

### Edge Case — Path Overflow

> Jika gabungan `source_dir` + path melebihi `PATH_MAX`, tidak boleh terjadi buffer overflow.

→ `build_path` memeriksa total panjang sebelum melakukan `memcpy`. Jika overflow, fungsi langsung return tanpa menulis apapun.

```c
/* kenz_rescue.c */
static void build_path(char fpath[PATH_MAX], const char *path)
{
    size_t slen = strlen(source_dir);
    size_t plen = strlen(path);
    if (slen + plen >= PATH_MAX) return;
    memcpy(fpath, source_dir, slen);
    memcpy(fpath + slen, path, plen + 1);
}
```

> Guard `slen + plen >= PATH_MAX` memastikan total karakter termasuk null-terminator tidak melebihi buffer. Kondisi ini tidak akan terpicu di penggunaan normal karena `source_dir` sudah divalidasi via `realpath`.

---

### Edge Case — malloc Gagal

> Jika sistem kehabisan memori saat membangun konten `tujuan.txt`.

→ `build_tujuan_content` mengembalikan `NULL` jika `malloc` gagal. Caller di `kenz_read` mendeteksi ini dan mengembalikan `-ENOMEM`.

```c
/* kenz_rescue.c */
char *result = malloc(rlen);
if (!result) return NULL;
```

```c
/* kenz_rescue.c */
char *content = build_tujuan_content();
if (!content) return -ENOMEM;
```

> Dua lapis pengecekan: `build_tujuan_content` tidak crash saat `malloc` gagal, dan `kenz_read` mengembalikan error POSIX yang valid ke FUSE.

---

### Edge Case — File Tidak Bisa Dibuka

> Jika salah satu `1.txt`–`7.txt` tidak bisa dibuka saat membangun `tujuan.txt`.

→ `fopen` yang gagal menyebabkan iterasi file tersebut di-skip dengan `continue`. Fragmen dari file lain tetap dikumpulkan.

```c
/* kenz_rescue.c */
FILE *f = fopen(fpath, "r");
if (!f) continue;
```

> Program tidak berhenti jika satu file tidak tersedia. Koordinat dari file yang berhasil dibaca tetap digabungkan ke output.

---

### Edge Case — tujuan.txt Tidak Bisa Ditulis

> Jika ada proses yang mencoba membuka `tujuan.txt` dengan mode write.

→ `kenz_open` memeriksa flag akses. Jika bukan `O_RDONLY`, dikembalikan `-EACCES`.

```c
/* kenz_rescue.c */
static int kenz_open(const char *path, struct fuse_file_info *fi)
{
    if (strcmp(path, "/tujuan.txt") == 0) {
        if ((fi->flags & O_ACCMODE) != O_RDONLY) return -EACCES;
        return 0;
    }
    /* ... */
}
```

> File virtual `tujuan.txt` bersifat read-only. Upaya write akan ditolak dengan `Permission denied`, menjaga integritas konten yang selalu dibangkitkan fresh dari source.

---

## Dokumentasi Screenshot

### 1. Compile Program

![assets/soal1/Compile kenz_rescue.c.png](<assets/soal1/Compile kenz_rescue.c.png>)

Menampilkan perintah compile `kenz_rescue.c` menggunakan `gcc` dengan flag FUSE, dan output binary `kenz_rescue` berhasil terbuat tanpa error maupun warning.

```bash
gcc -Wall `pkg-config fuse --cflags` kenz_rescue.c -o kenz_rescue `pkg-config fuse --libs`
ls
```

---

### 2. Mount FUSE

![assets/soal1/Mount_FUSE.png](assets/soal1/Mount_FUSE.png)

Menampilkan perintah `./kenz_rescue amba_files mnt` berhasil dijalankan, dan verifikasi dengan `mountpoint mnt` menunjukkan `mnt is a mountpoint`.

```bash
./kenz_rescue amba_files mnt
mountpoint mnt
```

---

### 3. ls mnt/ — 8 Entry

![assets/soal1/ls mnt.png](<assets/soal1/ls mnt.png>)

Menampilkan output `ls mnt/` yang berisi delapan entry: `1.txt` sampai `7.txt` dan `tujuan.txt`. Membuktikan passthrough berhasil dan file virtual ter-inject.

```bash
ls mnt/
```

---

### 4. ls amba_files/ — 7 Entry

![assets/soal1/ls amba_files.png](<assets/soal1/ls amba_files.png>)

Menampilkan output `ls amba_files/` yang hanya berisi tujuh entry (`1.txt`–`7.txt`), membuktikan `tujuan.txt` tidak ada secara fisik di source directory.

```bash
ls amba_files/
```

---

### 5. cat mnt/1.txt vs cat amba_files/1.txt

![assets/soal1/Passthrough_identik.png](assets/soal1/Passthrough_identik.png)

Menampilkan output `cat mnt/1.txt` dan `cat amba_files/1.txt` yang identik, membuktikan passthrough bekerja dengan benar.

```bash
cat mnt/1.txt
cat amba_files/1.txt
```

---

### 6. Diff Loop — Semua File OK

![assets/soal1/Diff_loop.png](assets/soal1/Diff_loop.png)

Menampilkan hasil loop diff untuk semua 7 file yang semuanya menghasilkan output `N.txt OK`, membuktikan setiap file byte-identical antara `mnt/` dan `amba_files/`.

```bash
for i in 1 2 3 4 5 6 7; do
  diff mnt/$i.txt amba_files/$i.txt && echo "$i.txt OK"
done
```

---

### 7. cat mnt/tujuan.txt

![assets/soal1/cat_tujuan.png](assets/soal1/cat_tujuan.png)

Menampilkan output `cat mnt/tujuan.txt` dengan format `Tujuan Mas Amba: <koordinat>`, membuktikan konten dibangkitkan on-the-fly dari fragmen `KOORD:` di ketujuh file.

```bash
cat mnt/tujuan.txt
```

---

### 8. stat mnt/tujuan.txt

![assets/soal1/stat_tujuan.png](assets/soal1/stat_tujuan.png)

Menampilkan output `stat mnt/tujuan.txt` yang menunjukkan `Blocks: 0`, timestamp `1970-01-01`, dan ukuran (`Size`) konsisten dengan output `wc -c mnt/tujuan.txt`, membuktikan file tidak memiliki keberadaan fisik di disk.

```bash
stat mnt/tujuan.txt
wc -c mnt/tujuan.txt
```

---

### 9. Unmount

![assets/soal1/Unmount.png](assets/soal1/Unmount.png)

Menampilkan perintah `fusermount -u mnt` berhasil, diikuti verifikasi `mountpoint mnt` yang menunjukkan `mnt is not a mountpoint`.

```bash
fusermount -u mnt
mountpoint mnt
```
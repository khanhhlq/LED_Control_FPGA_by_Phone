// Adapted for ZC706: AXI4-Lite LED control via Linux UIO.
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>

#define MY_IP_BASE_PHYS  UINT64_C(0x43C00000)
#define REG_MMAP_SIZE    0x1000u
#define UIO_MY_IP        "MY_IP"

typedef uint64_t U64;
typedef uint32_t U32;

static struct {
    U64 reg_phys;
    volatile U32 *pio_32_mmap;
} MY_IP_info;

// Read an unsigned value from a UIO sysfs attribute.
static int read_uio_value(const char *dev, const char *attr, U64 *value)
{
    char path[512], buf[64], *end;
    FILE *fp;
    unsigned long long n;

    snprintf(path, sizeof(path), "/sys/class/uio/%s/maps/map0/%s", dev, attr);
    fp = fopen(path, "r");
    if (!fp) return -1;
    if (!fgets(buf, sizeof(buf), fp)) { fclose(fp); return -1; }
    fclose(fp);
    errno = 0;
    n = strtoull(buf, &end, 0);
    if (errno || end == buf || (*end != '\n' && *end != '\0')) return -1;
    *value = (U64)n;
    return 0;
}

static int is_target_dev(const char *dev)
{
    char path[512], name[64];
    FILE *fp;
    snprintf(path, sizeof(path), "/sys/class/uio/%s/name", dev);
    fp = fopen(path, "r");
    if (!fp) return 0;
    if (!fgets(name, sizeof(name), fp)) { fclose(fp); return 0; }
    fclose(fp);
    name[strcspn(name, "\r\n")] = '\0';
    return strcmp(name, UIO_MY_IP) == 0;
}

// Find MY_IP, verify map0, and map its first 4 KiB.
static int fpga_open(void)
{
    DIR *dir;
    struct dirent *entry;
    char path[512];
    U64 addr, size, offset;
    int fd;
    void *mapped;

    dir = opendir("/sys/class/uio");
    if (!dir) { perror("opendir UIO"); return -1; }

    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, "uio", 3) != 0 || !is_target_dev(entry->d_name)) continue;
        if (read_uio_value(entry->d_name, "addr", &addr) ||
            read_uio_value(entry->d_name, "size", &size) ||
            read_uio_value(entry->d_name, "offset", &offset) ||
            addr != MY_IP_BASE_PHYS || size < REG_MMAP_SIZE || offset != 0) {
            fprintf(stderr, "Skipping %s: unexpected UIO map0.\n", entry->d_name);
            continue;
        }
        snprintf(path, sizeof(path), "/dev/%s", entry->d_name);
        fd = open(path, O_RDWR | O_SYNC);
        if (fd < 0) { perror("open UIO"); closedir(dir); return -1; }
        mapped = mmap(NULL, REG_MMAP_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (mapped == MAP_FAILED) {
            perror("mmap UIO"); close(fd); closedir(dir); return -1;
        }
        close(fd);
        closedir(dir);
        MY_IP_info.reg_phys = addr;
        MY_IP_info.pio_32_mmap = (volatile U32 *)mapped;
        return 1;
    }
    closedir(dir);
    fprintf(stderr, "UIO device MY_IP with expected map0 not found.\n");
    return -1;
}

static void fpga_close(void)
{
    if (MY_IP_info.pio_32_mmap != NULL) {
        if (munmap((void *)MY_IP_info.pio_32_mmap, REG_MMAP_SIZE) != 0)
            perror("munmap UIO");
        MY_IP_info.pio_32_mmap = NULL;
    }
}

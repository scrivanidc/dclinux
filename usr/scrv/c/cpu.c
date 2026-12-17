#include <stdio.h>
#include <unistd.h>

int main() {
    unsigned long long a[4], b[4];
    while (1) {
        FILE *f = fopen("/proc/stat", "r");
        fscanf(f, "cpu %llu %llu %llu %llu", &a[0], &a[1], &a[2], &a[3]);
        fclose(f);
        sleep(1);
        f = fopen("/proc/stat", "r");
        fscanf(f, "cpu %llu %llu %llu %llu", &b[0], &b[1], &b[2], &b[3]);
        fclose(f);

        unsigned long long total = (b[0]+b[1]+b[2]+b[3]) - (a[0]+a[1]+a[2]+a[3]);
        unsigned long long idle = b[3] - a[3];
        printf("\rCPU uso: %.1f%%", 100.0 * (total - idle) / total);
        fflush(stdout);
    }
    return 0;
}


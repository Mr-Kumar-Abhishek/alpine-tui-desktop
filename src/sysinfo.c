#include "desktop.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

static bool pidfile_running(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) return false;
    long pid = 0;
    int ok = fscanf(fp, "%ld", &pid);
    fclose(fp);
    if (ok != 1 || pid <= 1) return false;
    return (kill((pid_t)pid, 0) == 0);
}

void sysinfo_init(SysInfo *si) {
    memset(si, 0, sizeof(*si));
    snprintf(si->os_name, sizeof(si->os_name), "Alpine Linux");
    snprintf(si->hostname, sizeof(si->hostname), "localhost");
    snprintf(si->arch, sizeof(si->arch), "unknown");

    FILE *fp = fopen("/etc/os-release", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strncmp(line, "PRETTY_NAME=", 12) == 0) {
                char *val = line + 12;
                if (*val == '"') val++;
                char *end = strpbrk(val, "\"\r\n");
                if (end) *end = '\0';
                snprintf(si->os_name, sizeof(si->os_name), "%s", val);
                break;
            }
        }
        fclose(fp);
    }

    if (gethostname(si->hostname, sizeof(si->hostname) - 1) != 0) {
        snprintf(si->hostname, sizeof(si->hostname), "alpine");
    }
    si->hostname[sizeof(si->hostname) - 1] = '\0';

    struct utsname uts;
    if (uname(&uts) == 0) {
        snprintf(si->arch, sizeof(si->arch), "%s", uts.machine);
    }

    sysinfo_refresh(si, true);
}

void sysinfo_refresh(SysInfo *si, bool force) {
    time_t now = time(NULL);
    if (!force && (now - si->updated_at) < 2) return;
    si->updated_at = now;

    /* Load average */
    FILE *fp = fopen("/proc/loadavg", "r");
    if (fp) {
        if (fscanf(fp, "%lf %lf %lf", &si->load1, &si->load5, &si->load15) != 3) {
            si->load1 = si->load5 = si->load15 = 0.0;
        }
        fclose(fp);
    }

    /* Uptime */
    fp = fopen("/proc/uptime", "r");
    if (fp) {
        double up = 0.0;
        if (fscanf(fp, "%lf", &up) == 1) {
            si->uptime_sec = (unsigned long)up;
        }
        fclose(fp);
    }

    /* Memory */
    fp = fopen("/proc/meminfo", "r");
    if (fp) {
        char line[256];
        unsigned long total = 0, avail = 0, free_k = 0;
        while (fgets(line, sizeof(line), fp)) {
            if (sscanf(line, "MemTotal: %lu kB", &total) == 1) continue;
            if (sscanf(line, "MemAvailable: %lu kB", &avail) == 1) continue;
            if (sscanf(line, "MemFree: %lu kB", &free_k) == 1) continue;
        }
        fclose(fp);
        si->mem_total_kb = total;
        si->mem_avail_kb = avail ? avail : free_k;
    }

    /* Root filesystem usage */
    struct statvfs st;
    if (statvfs("/", &st) == 0 && st.f_blocks > 0) {
        unsigned long long total_b = (unsigned long long)st.f_blocks * st.f_frsize;
        unsigned long long free_b  = (unsigned long long)st.f_bavail * st.f_frsize;
        si->disk_total_mb = (unsigned long)(total_b / (1024ULL * 1024ULL));
        si->disk_used_mb  = (unsigned long)((total_b - free_b) / (1024ULL * 1024ULL));
    }

    /* Local daemons */
    si->scanner_running = pidfile_running("/var/run/file-watch-scanner.pid");
    si->gitea_running   = pidfile_running("/var/run/gitea.pid");
}

void sysinfo_format_uptime(unsigned long sec, char *buf, size_t sz) {
    unsigned long days = sec / 86400;
    unsigned long hrs  = (sec % 86400) / 3600;
    unsigned long mins = (sec % 3600) / 60;
    if (days > 0) {
        snprintf(buf, sz, "%lud %luh %lum", days, hrs, mins);
    } else if (hrs > 0) {
        snprintf(buf, sz, "%luh %lum", hrs, mins);
    } else {
        snprintf(buf, sz, "%lum %lus", mins, sec % 60);
    }
}

/* SPDX-License-Identifier: MIT
   The unit's own USB service writes a small text file for every device, for every driver it started and for every mounted
   partition (lines "name:kind:value"). These are read here. Only for a device without a driver, which says that its kind is
   in its interfaces, the USB library of the unit is asked for the description that the device gave when it was plugged in. */
#include "synkit/usb.h"
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define PLACE "/pps/qnx/"
enum { TEXT = 4096 };

static int read_text(const char *folder, const char *name, char *text) {
    char path[320];
    if (snprintf(path, sizeof path, PLACE "%s/%s", folder, name) >= (int)sizeof path) return -1;
    int f = open(path, O_RDONLY);
    if (f < 0) return -1;
    int n = (int)read(f, text, TEXT - 1);                    /* the service hands out the whole text at once */
    close(f);
    if (n <= 0) return -1;
    text[n] = 0;
    return 0;
}
static int value(const char *text, const char *name, char *out, unsigned size) {       /* 1 if it is there */
    unsigned n = (unsigned)strlen(name), k = 0;
    out[0] = 0;
    for (const char *line = text; line && *line; line = (line = strchr(line, '\n')) ? line + 1 : 0) {
        if (strncmp(line, name, n) || line[n] != ':') continue;
        const char *kind = line + n + 1, *v = strchr(kind, ':');
        if (!v || memchr(kind, '\n', (unsigned)(v - kind))) return 0;
        int quoted = !strncmp(kind, "json:", 5) && v[1] == '"';
        for (v += quoted ? 2 : 1; *v && *v != '\n' && !(quoted && *v == '"') && k + 1 < size; v++) {
            if (quoted && *v == '\\' && v[1] && v[1] != '\n') v++;
            out[k++] = *v;
        }
        while (k && ((*v & 0xc0) == 0x80) && (out[k - 1] & 0x80)) if ((out[--k] & 0xc0) == 0xc0) break;    /* no half letters */
        out[k] = 0;
        return 1;
    }
    return 0;
}
static int number(const char *text, const char *name) {
    char v[24];
    return value(text, name, v, sizeof v) ? (int)strtol(v, 0, 0) : 0;
}
static const char *last_part(const char *path) { const char *p = strrchr(path, '/'); return p ? p + 1 : path; }

/* ---- the kind of a device ---- */
static synkit_usb_type kind_of(int c, int sub, int protocol) {                             /* the public USB class codes */
    switch (c) {
    case 0x01: return SYNKIT_USB_AUDIO;
    case 0x02: return sub == 0x06 || sub == 0x0c || sub == 0x0d || (sub == 0x02 && protocol == 0xff) ? SYNKIT_USB_NETWORK : SYNKIT_USB_SERIAL;
    case 0x03: return protocol == 1 ? SYNKIT_USB_KEYBOARD : protocol == 2 ? SYNKIT_USB_MOUSE : SYNKIT_USB_INPUT;
    case 0x06: return SYNKIT_USB_PHONE;
    case 0x07: return SYNKIT_USB_PRINTER;
    case 0x08: return SYNKIT_USB_STORAGE;
    case 0x09: return SYNKIT_USB_HUB;
    case 0x0a: return SYNKIT_USB_SERIAL;
    case 0x0e: return SYNKIT_USB_VIDEO;
    case 0xe0: return sub == 1 && protocol == 1 ? SYNKIT_USB_BLUETOOTH : sub == 1 && protocol == 3 ? SYNKIT_USB_NETWORK : SYNKIT_USB_OTHER;
    case 0x00: return SYNKIT_USB_UNKNOWN;
    }
    return SYNKIT_USB_OTHER;
}
static synkit_usb_type kind_by_number(int vendor, int product) {                          /* devices that do not use the class codes */
    if (vendor == 0x05ac && product >= 0x1200 && product < 0x1300) return SYNKIT_USB_PHONE;                       /* Apple */
    if (vendor == 0x18d1 && product >= 0x2d00 && product <= 0x2d05) return SYNKIT_USB_PHONE;                      /* Android, connected to a car */
    if (vendor == 0x0403 || vendor == 0x1a86 || vendor == 0x10c4 || vendor == 0x067b) return SYNKIT_USB_SERIAL;   /* FTDI, WCH, Silicon Labs, Prolific */
    return SYNKIT_USB_UNKNOWN;
}

/* The unit's USB library */
typedef struct { const char *path; unsigned short vusb, vusbd; unsigned flags; int argc; char **argv; unsigned events; void *ident, *functions;
                 unsigned short wait; unsigned char rest[14]; } Connect;
typedef struct { unsigned char path, number; unsigned short generation; unsigned ident[5], config, interface, alternate; } Instance;
static synkit_usb_type ask(const synkit_usb_device *u, int configuration) {
    static int (*connect)(Connect *, void **), (*attach)(void *, Instance *, unsigned, void **), (*detach)(void *), (*disconnect)(void *);
    static unsigned char *(*describe)(void *, unsigned char, unsigned char, unsigned char, void **);
    static int state;
    if (!state) {
        void *h = dlopen("libusbdi.so.2", RTLD_NOW | RTLD_LOCAL);
        state = -1;
        if (h) {
            *(void **)&connect = dlsym(h, "usbd_connect"); *(void **)&attach = dlsym(h, "usbd_attach"); *(void **)&detach = dlsym(h, "usbd_detach");
            *(void **)&disconnect = dlsym(h, "usbd_disconnect"); *(void **)&describe = dlsym(h, "usbd_interface_descriptor");
            if (connect && attach && detach && disconnect && describe) state = 1;
        }
    }
    if (state < 0) return SYNKIT_USB_UNKNOWN;
    Connect c = {.path = "/dev/otg/io-usb-otg", .vusb = 0x0110, .vusbd = 0x0101};
    void *connection = 0;
    synkit_usb_type found = SYNKIT_USB_UNKNOWN;
    if (connect(&c, &connection)) return found;
    for (int k = 0; k < 8; k++) {                                                      /* its interfaces */
        Instance i = {.path = (unsigned char)u->bus, .number = (unsigned char)u->number, .ident = {(unsigned)u->vendor, (unsigned)u->product, ~0u, ~0u, ~0u},
                      .config = (unsigned)configuration, .interface = (unsigned)k};                /* ~0: any class */
        void *device = 0, *node = 0;
        if (attach(connection, &i, 0, &device)) {
            i.config = i.interface = 0;                      /* no configuration is chosen yet (several, and no driver) */
            if (k || attach(connection, &i, 0, &device)) break;
        }
        const unsigned char *d = describe(device, (unsigned char)configuration, (unsigned char)k, 0, &node);
        synkit_usb_type t = d ? kind_of(d[5], d[6], d[7]) : SYNKIT_USB_UNKNOWN;
        if (found == SYNKIT_USB_UNKNOWN || (found == SYNKIT_USB_OTHER && t != SYNKIT_USB_UNKNOWN)) found = t;       /* the first one that says something */
        detach(device);
    }
    disconnect(connection);
    return found;
}
/* A device never changes its description, so it is asked once. The unit gives the same number to the next device. */
static struct { synkit_usb_device d; int used, seen; } known[SYNKIT_USB_MAX];
static synkit_usb_type ask_once(const synkit_usb_device *d, int configuration) {
    int place = 0;
    for (int i = 0; i < SYNKIT_USB_MAX; i++) {
        const synkit_usb_device *k = &known[i].d;
        if (!known[i].used) { place = i; continue; }
        if (k->bus == d->bus && k->number == d->number && k->vendor == d->vendor && k->product == d->product && !strcmp(k->name, d->name) && !strcmp(k->serial, d->serial)) {
            known[i].seen = 1;
            return k->type;
        }
    }
    known[place].d = *d; known[place].used = known[place].seen = 1;
    return known[place].d.type = ask(d, configuration);
}

/* ---- the list ---- */
static void add_folder(synkit_usb_device *d, const char *text) {
    char v[64];
    if (d->folders >= SYNKIT_USB_FOLDERS || !value(text, "mount", v, sizeof v) || !v[0]) return;
    synkit_usb_folder *f = &d->folder[d->folders++];
    strcpy(f->path, v);
    value(text, "label", f->label, sizeof f->label);
    value(text, "fs_type", v, sizeof v);                                               /* "dos (fat32)" */
    char *inner = strchr(v, '('), *end = inner ? strchr(inner, ')') : 0;
    if (end) *end = 0;
    snprintf(f->format, sizeof f->format, "%s", end ? inner + 1 : v);
    char size[24], count[24];
    value(text, "blocks_size", size, sizeof size); value(text, "blocks_total", count, sizeof count);
    f->size = strtoll(size, 0, 0) * strtoll(count, 0, 0);
    f->read_only = number(text, "read_only") != 0;
}
static void add_drivers(synkit_usb_device *d, const char *file) {      /* driver -> device, and partition -> driver */
    char text[TEXT], v[128];
    DIR *drivers = opendir(PLACE "driver"), *mounts;
    if (!drivers) return;
    for (struct dirent *e; (e = readdir(drivers));) {
        if (e->d_name[0] == '.' || read_text("driver", e->d_name, text) || !value(text, "PPS_DEVICE_ID", v, sizeof v) || strcmp(last_part(v), file)) continue;
        synkit_usb_type t = kind_of(number(text, "interface_class"), number(text, "interface_subclass"), number(text, "interface_protocol"));
        if (d->type == SYNKIT_USB_UNKNOWN || d->type == SYNKIT_USB_OTHER || t == SYNKIT_USB_STORAGE) d->type = t;
        char driver[64];
        snprintf(driver, sizeof driver, "%s", e->d_name);
        if (!(mounts = opendir(PLACE "mount"))) continue;
        for (struct dirent *m; (m = readdir(mounts));)
            if (m->d_name[0] != '.' && !read_text("mount", m->d_name, text) && value(text, "PPS_DRIVER_ID", v, sizeof v) && !strcmp(last_part(v), driver)) add_folder(d, text);
        closedir(mounts);
    }
    closedir(drivers);
}
static int by_place(const void *a, const void *b) {
    const synkit_usb_device *x = a, *y = b;
    return x->bus != y->bus ? x->bus - y->bus : x->number - y->number;
}
static int by_path(const void *a, const void *b) { return strcmp(((const synkit_usb_folder *)a)->path, ((const synkit_usb_folder *)b)->path); }
int synkit_usb_list(synkit_usb_device *list, int max) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    char text[TEXT];
    int n = 0;
    DIR *devices = opendir(PLACE "device");
    if (!devices) return -1;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < SYNKIT_USB_MAX; i++) known[i].seen = 0;
    for (struct dirent *e; n < max && (e = readdir(devices));) {
        if (strncmp(e->d_name, "usb-", 4) || read_text("device", e->d_name, text)) continue;                  /* gone in the meantime */
        synkit_usb_device *d = &list[n++];
        memset(d, 0, sizeof *d);
        value(text, "product", d->name, sizeof d->name); value(text, "manufacturer", d->maker, sizeof d->maker); value(text, "serial_number", d->serial, sizeof d->serial);
        d->vendor = number(text, "vendor_id"); d->product = number(text, "product_id"); d->bus = number(text, "busno"); d->number = number(text, "devno");
        d->type = kind_by_number(d->vendor, d->product);
        if (d->type != SYNKIT_USB_UNKNOWN) { add_drivers(d, e->d_name); continue; }
        int c = number(text, "device_class");
        d->type = c == 0xef || c == 0x02 ? SYNKIT_USB_UNKNOWN : kind_of(c, number(text, "device_subclass"), number(text, "device_protocol"));       /* these two: see the interfaces */
        add_drivers(d, e->d_name);
        if (d->type == SYNKIT_USB_UNKNOWN) d->type = ask_once(d, number(text, "configuration"));
        if (d->type == SYNKIT_USB_UNKNOWN && c == 0x02) d->type = SYNKIT_USB_SERIAL;
    }
    for (int i = 0; i < SYNKIT_USB_MAX; i++) if (!known[i].seen) known[i].used = 0;           /* unplugged: forget it */
    pthread_mutex_unlock(&lock);
    closedir(devices);
    qsort(list, (unsigned)n, sizeof *list, by_place);
    for (int i = 0; i < n; i++) qsort(list[i].folder, (unsigned)list[i].folders, sizeof *list[i].folder, by_path);
    return n;
}
const char *synkit_usb_type_name(synkit_usb_type t) {
    static const char *const names[] = {"unknown", "storage", "keyboard", "mouse", "input", "phone", "serial", "network", "audio", "video", "bluetooth", "printer", "hub", "other"};
    return (unsigned)t < sizeof names / sizeof *names ? names[t] : names[0];
}

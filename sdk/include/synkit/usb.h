/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/usb.h
 * @brief What is plugged into the unit's USB ports.
 */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_usb USB devices
 * @brief What is plugged in, what it is, and in which folder its files are.
 *
 * Only reading, and it works without synkit_car_start(). More in docs/usb.md.
 *
 * @code{.c}
 * synkit_usb_device d[SYNKIT_USB_MAX];
 * int n = synkit_usb_list(d, SYNKIT_USB_MAX);
 * for (int i = 0; i < n; i++)
 *     printf("%s: %s, folder %s\n", synkit_usb_type_name(d[i].type), d[i].name, d[i].folders ? d[i].folder[0].path : "none");
 * @endcode
 * @{
 */

/** Sizes of the lists. */
enum synkit_usb_limits {
    SYNKIT_USB_MAX = 16,            /**< devices: room that is always enough for synkit_usb_list() */
    SYNKIT_USB_FOLDERS = 4          /**< folders of one device */
};

/** Kinds of devices. */
typedef enum {
    SYNKIT_USB_UNKNOWN,         /**< the device does not say, or could not be asked */
    SYNKIT_USB_STORAGE,         /**< stick, disk, card reader */
    SYNKIT_USB_KEYBOARD,        /**< keyboard */
    SYNKIT_USB_MOUSE,           /**< mouse */
    SYNKIT_USB_INPUT,           /**< another input device: gamepad, joystick, remote control ... */
    SYNKIT_USB_PHONE,           /**< phone, camera or music player */
    SYNKIT_USB_SERIAL,          /**< serial adapter, Arduino, modem */
    SYNKIT_USB_NETWORK,         /**< network adapter */
    SYNKIT_USB_AUDIO,           /**< sound card, microphone */
    SYNKIT_USB_VIDEO,           /**< camera that sends live pictures */
    SYNKIT_USB_BLUETOOTH,       /**< Bluetooth adapter */
    SYNKIT_USB_PRINTER,         /**< printer */
    SYNKIT_USB_HUB,             /**< the unit usually leaves hubs out of its list */
    SYNKIT_USB_OTHER            /**< it has a kind of its own */
} synkit_usb_type;

/** Where the files of a device are: one for each partition. */
typedef struct {
    char path[64];          /**< "/fs/usb0": open files in it with fopen as usual */
    char label[64];         /**< the name of the stick, may be empty */
    char format[24];        /**< "fat32" ... */
    long long size;         /**< bytes, 0 if not known */
    int read_only;          /**< 1: files cannot be written, 0: they can */
} synkit_usb_folder;

/** One device. */
typedef struct {
    synkit_usb_type type;   /**< what it is */
    char name[64];          /**< as the device says, may be empty */
    char maker[64];         /**< as the device says, may be empty */
    char serial[64];        /**< serial number, may be empty. It identifies the device and so its owner: do not pass it on */
    int vendor;             /**< USB number of the maker, such as 0x046d */
    int product;            /**< USB number of the product, such as 0xc216 */
    int bus;                /**< the unit's number for the USB bus it is on */
    int number;             /**< its number on that bus; the next device can get the same one */
    int folders;            /**< how many entries of `folder` are filled; 0: not mounted */
    synkit_usb_folder folder[SYNKIT_USB_FOLDERS];       /**< its folders; phones have one too when they share their files */
} synkit_usb_device;

/**
 * Lists the devices. A stick shows up at once, and its folder one or two seconds later. Call it again to see changes, once a
 * second is enough.
 * @param[out] list  is filled with the devices
 * @param max        how many fit into it, at best #SYNKIT_USB_MAX
 * @return how many were filled; -1 if this unit does not tell
 */
int synkit_usb_list(synkit_usb_device *list, int max);

/**
 * Name of a kind of device.
 * @param type  the kind
 * @return "storage", "input" ...
 */
const char *synkit_usb_type_name(synkit_usb_type type);

/** @} */

#ifdef __cplusplus
}
#endif

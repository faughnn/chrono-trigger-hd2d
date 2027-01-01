/* A data-free Mac bundle. Keep the signed app intact and allow the owner to keep
   a locally converted data file anywhere. Called on the main thread at start. */
#import <Cocoa/Cocoa.h>
#include "data/own_files.h"
#include <stdio.h>
#include <string.h>

static NSString *dataPath;

static bool accepts(NSString *path)
{
    if (!path.length) return false;
    FILE *f = fopen(path.fileSystemRepresentation, "rb");
    if (!f) return false;
    struct { char magic[8]; uint32_t version, reserved, sections, size; } h;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && memcmp(h.magic, "CTDATA\0\0", 8) == 0 &&
              h.version == 2 && h.sections > 0 && h.sections < 4096 && h.size >= sizeof h + h.sections * 64 &&
              fseek(f, 0, SEEK_END) == 0 && ftell(f) == h.size;
    fclose(f);
    if (ok) dataPath = [path copy];
    return ok;
}

bool mac_choose_data(void)
{
    @autoreleasepool {
        NSString *folder = NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent;
        NSUserDefaults *settings = NSUserDefaults.standardUserDefaults;
        NSString *key = @"TruceGameDataPath";
        if (accepts([folder stringByAppendingPathComponent:@"game.dat"]) || accepts([settings stringForKey:key])) return true;
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp activateIgnoringOtherApps:YES];
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.message = @"Select game.dat, the data converted from your two cartridges.";
        panel.canChooseDirectories = NO;
        panel.allowsMultipleSelection = NO;
        while ([panel runModal] == NSModalResponseOK) {
            if (accepts(panel.URL.path)) {
                [settings setObject:dataPath forKey:key];
                return true;
            }
            panel.message = @"This file is not a compatible game.dat. Choose the converted data file.";
        }
        return false;
    }
}

OwnFile *own_file_open(const char *name)
{
    if (strcmp(name, "game.dat") != 0) return NULL;
    @autoreleasepool {
        return (OwnFile *)fopen(dataPath.fileSystemRepresentation, "rb");
    }
}
size_t own_file_read(OwnFile *file, void *to, size_t bytes) { return fread(to, 1, bytes, (FILE *)file); }
void own_file_close(OwnFile *file) { fclose((FILE *)file); }
bool own_files_can_be_added(void) { return false; }
bool own_files_ask(void) { return false; }

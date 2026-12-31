// Installs a local copy of the mod zip into a fake SD card: ./test_install <mod.zip> <empty folder>
#include <cassert>
#include "../src/core.h"
int main(int argc, char **argv) {
    assert(argc == 3);
    string sd = argv[2], stage = sd + "/stage", old = modDir(sd, 0) + "/content/Pack/old.bin";
    mkdirs(old, sd.size() - 1);
    fclose(fopen(old.c_str(), "wb"));
    vector<Staged> files;
    Progress none = [](double) { return true; };
    string err = unpack(MOD, argv[1], stage, sd, "aroma", 0, files, none);
    if (err.empty()) err = commit(stage, sd, 0, files);
    printf("files=%zu error=%s\n", files.size(), err.c_str());
    assert(err.empty() && !files.empty() && modInstalled(sd, 0));
    assert(!fopen(old.c_str(), "rb"));   // the previous mod is gone
    puts("OK");
}

// squabble-import: converts the player's own copy of Quarrel (XBLA) into the
// asset folder the game reads. Accepts the STFS package, a zip holding it, or an
// already-extracted folder. Nothing it reads or writes is ever committed here.
#include <cstdio>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: squabble-import <quarrel-package|zip|folder> <output-dir>\n");
        return 2;
    }
    std::fprintf(stderr, "importer not implemented yet (see Linear: Quarrel Decomp)\n");
    return 1;
}

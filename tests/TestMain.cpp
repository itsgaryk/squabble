// Minimal test runner. Tests that need imported assets must skip when
// SQUABBLE_ASSETS is not set, because this repository has no game data.
#include <cstdio>
int main() {
    std::puts("ok");
    return 0;
}

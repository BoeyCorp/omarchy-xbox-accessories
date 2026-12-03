// omarchy-xbox-accessories: configure an Xbox Elite Series 2 controller, like
// Xbox Accessories on Windows.

#include <cstring>

#include "modes.h"

int main(int argc, char *argv[]) {
    const char *command = argc > 1 ? argv[1] : "open";
    if (std::strcmp(command, "open") == 0)
        return runGui(argc, argv);
    if (std::strcmp(command, "daemon") == 0)
        return runDaemon(argc, argv);
    return runCli(argc, argv);
}

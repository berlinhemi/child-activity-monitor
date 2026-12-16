#include <iostream>

#include "ActivityInterval.h"
#include "ProcessInfo.h"
#include "Session.h"

int main() {
#ifdef _DEBUG
    std::cout << "child-activity-monitor: debug build, console output enabled\n";
#endif
    return 0;
}

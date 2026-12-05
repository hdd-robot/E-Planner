#include <eplanner/EPlanner.hpp>

#include <cstring>
#include <iostream>

int main() {
    if (std::strcmp(eplanner::version(), EPLANNER_VERSION_STRING) != 0) {
        std::cerr << "header/library version mismatch\n";
        return 1;
    }
    std::cout << "E-Planner " << eplanner::version() << " found\n";
    return 0;
}

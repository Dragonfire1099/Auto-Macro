
#include "dpcore.hpp"
#include "dp/e9census.hpp"

int main(int argc, char** argv) {
    const int rc = dpcore::cliMain(argc, argv);
    e9cReport();
    return rc;
}

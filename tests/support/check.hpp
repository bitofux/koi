#ifndef KOI_TESTS_SUPPORT_CHECK_HPP
#define KOI_TESTS_SUPPORT_CHECK_HPP

#include <cstdlib>
#include <iostream>

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << " FAILED: " #cond << std::endl;            \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)

#endif // KOI_TESTS_SUPPORT_CHECK_HPP

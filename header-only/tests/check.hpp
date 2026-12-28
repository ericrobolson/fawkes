#pragma once
#include <cstdlib>
#include <iostream>
#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      std::cerr << "failed line " << __LINE__ << " " << #x << "\n";                                \
      std::abort();                                                                                \
    }                                                                                              \
  } while (false)

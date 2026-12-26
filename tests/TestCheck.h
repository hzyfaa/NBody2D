#ifndef TEST_CHECK_H
#define TEST_CHECK_H

#include <cstdio>
#include <cstdlib>

inline void check(bool passed, const char *message)
{
  if (!passed)
  {
    std::fprintf(stderr, "Check failed: %s\n", message);
    std::exit(EXIT_FAILURE);
  }
}

#endif

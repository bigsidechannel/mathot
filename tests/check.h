#ifndef MATHOT_TEST_CHECK_H
#define MATHOT_TEST_CHECK_H
#include <stdio.h>
#include <stdlib.h>

// Release derlemesinde de koşulu bir kez çalıştır.
#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      printf("%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  } while (0)
#endif

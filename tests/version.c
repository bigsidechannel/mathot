#include <mathot/mathot.h>
#include <string.h>

int main(int argc, char **argv) {
  const char *version = mt_version();
  return argc != 2 || !version || !*version || strcmp(version, argv[1]) != 0;
}

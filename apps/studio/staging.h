#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

bool studio_reserve_stage_file(const char *dst, char *out_tmp, size_t out_cap,
                               FILE **out_fp);

uint64_t studio_rules_checksum(const char *data, size_t len);

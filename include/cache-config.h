#pragma once

#include <stdint.h>

#include <local-types/dtypes.h>


// cache-config.c
int unQuote(char** sp);
int loadConfig(config_t* config);
int generateConfig(config_t* config);
void storeCache(const AppCache *cache);
void loadCache(AppCache *cache);
int parseU64(const char *str, uint64_t *out);

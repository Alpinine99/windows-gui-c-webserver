#pragma once

#include <stdint.h>

#include <local-types/dtypes.h>


// cache-config.c
int unQuote(char** sp);

int loadConfig(config_t* config);
int generateConfig(config_t* config);

void storeCache(AppCache *cache);
int loadCache(AppCache *cache);

int appDir(char *appdir, size_t size);
int parseU64(const char *str, uint64_t *out);

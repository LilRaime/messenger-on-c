#ifndef UTILS_H
#define UTILS_H

#include "common.h"

extern client_t *clients[MAX_CLIENTS];
extern pthread_mutex_t clients_mutex;

void sha256_hash(const char *string, char outbuffer[PSSWD_LEN]);
void str_trim_lf(char* arr, int length);
void str_overwrite_stdout();
const char *print_commands();

#endif


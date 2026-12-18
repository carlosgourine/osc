#ifndef CONNMGR_H
#define CONNMGR_H

#include "sbuffer.h"

typedef struct{
    int port;
    int max_conn;
    sbuffer_t *buffer;
    int failed;
} connmgr_args_t;

void *connmgr_run(void *arg);

#endif
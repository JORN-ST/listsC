//
// Created by a-zak on 20.03.2021.
//
#include <stdio.h>
#include <stdlib.h>
#include "main_sqllite.h"


static int dbThreadSafe()
{
    sqlite3_threadsafe();
}

void start_db(void)
{
    int ret;
    ret = sqlite3_initialize();
    dbThreadSafe();
}

void down_db(void)
{
    int ret;
    ret = sqlite3_shutdown();

    printf("ret %d\n", ret);
}
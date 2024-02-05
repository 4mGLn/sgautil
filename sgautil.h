/*
    WeDataLab 2024
    Source code:    sgadebugtool.h
    Author:         Created by aMgLn
    Date:           January 2024
    Purpose:        debug SGA memory
    copyright (c) 2024 WeDataLab

    #run
    ./sgadumptool `sgaid.sh` [start_address] [size]
          start_address: HEX value of starting address (default: 0x6000000)
          size: read length as decimal
*/
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/time.h>
#include <sys/types.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>

void *sga_attach(int shmid, unsigned long base_);
bool checkSGArange(void *targetAddress, size_t readSize, int shmcount, void **sga_base, struct shmid_ds *shminfo);
void printMemoryValues(const void *start, size_t size, size_t columns);
int main(int argc, char *argv[]);

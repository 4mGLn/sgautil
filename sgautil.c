/*
    WeDataLab 2024
    Source code:    sgadebugtool.c
    Author:         Created by aMgLn
    Date:           January 2024
    Purpose:        debug SGA memory
    copyright (c) 2024 WeDataLab

    #run
    ./sgadumptool [:shmid] [:start_address] [size]
          start_address: HEX value of starting address (default: 0x6000000)
          size: read length as decimal (default: 8bytes)
*/
#if __INTELLISENSE__
#pragma diag_suppress BUFSIZ94
#endif

#include "sgautil.h"
#define DEFAULT_NUMOFCOL 16
#define MAX_COLUMNS      65536
#define SHMINFOPATH      "./shminfo"

static void cleanup(void **shmaddr, int shmcount, int *shmid_arr, struct shmid_ds *shminfo)
{
    for (int i = 0; i < shmcount; i++)
    {
        if (shmaddr[i] != NULL)
            shmdt(shmaddr[i]);
    }
    free(shmid_arr);
    free(shmaddr);
    free(shminfo);
}

void *sga_attach(int shmid, unsigned long base_)
{
    void *addr = shmat(shmid, (void *)base_, SHM_RDONLY);
    if (addr == (void *)-1)
    {
        printf("shm attach failed (shmid %d, address %p): %s\n", shmid, (void *)base_, strerror(errno));
        return NULL;
    }

    printf("shm attach successful : shmid %d, [%p]\n", shmid, addr);
    return addr;
}

bool checkSGArange(void *targetAddress, size_t readSize, int shmcount, void **sga_base, struct shmid_ds *shminfo)
{
    for (int i = 0; i < shmcount; i++)
    {
        if (targetAddress >= sga_base[i] &&
            targetAddress < (void *)((size_t)sga_base[i] + shminfo[i].shm_segsz) &&
            (void *)((size_t)targetAddress + readSize) <= (void *)((size_t)sga_base[i] + shminfo[i].shm_segsz))
        {
            return true;
        }
    }
    return false;
}

void printMemoryValues(const void *start, size_t size, size_t columns)
{
    const unsigned char *ptr = (const unsigned char *)start;
    char *strbuffer = malloc(columns + 1);
    if (!strbuffer)
    {
        perror("malloc");
        return;
    }
    size_t buffercounter = 0;

    printf("   address        offset[hex]     ");
    for (size_t col = 0; col < columns; col++)
    {
        printf("%02zx ", col);
    }
    printf("|   string value   |\n\n");

    for (size_t i = 0; i < size; i++)
    {
        if ((i + 1) % columns == 1)
        {
            printf("%#012zx %8zu[%#08zx]   ", (size_t)start + i, i, i);
        }

        strbuffer[buffercounter++] = (char)*ptr;
        printf("%02x ", *ptr++);

        if ((i + 1) % columns == 0 || i == size - 1)
        {
            printf("| ");
            for (size_t j = 0; j < columns; j++)
            {
                if (j < buffercounter)
                    printf("%c", (strbuffer[j] >= 32 && strbuffer[j] <= 126) ? strbuffer[j] : '.');
                else
                    printf(" ");
            }
            printf(" |\n");
            buffercounter = 0;
        }
    }

    if (size % columns != 0)
        printf("\n");
    free(strbuffer);
}

int main(int argc, char *argv[])
{
    FILE *fp;

    if (argc < 3)
    {
        printf("Usage error : %s address(hex) size(decimal) [option: number of column]\n", argv[0]);
        return 1;
    }

    if (!(fp = fopen(SHMINFOPATH, "r")))
    {
        perror("cannot open './shminfo'");
        exit(EXIT_FAILURE);
    }

    char buffer[256];

    int shmcount = 0;
    while (fgets(buffer, sizeof(buffer), fp))
        shmcount++;
    printf("shm count : %d\n", shmcount);

    int            *shmid   = malloc(sizeof(int)            * shmcount);
    void          **shmaddr = malloc(sizeof(void *)         * shmcount);
    struct shmid_ds *shminfo = malloc(sizeof(struct shmid_ds) * shmcount);
    if (!shmid || !shmaddr || !shminfo)
    {
        perror("malloc");
        free(shmid);
        free(shmaddr);
        free(shminfo);
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < shmcount; i++)
        shmaddr[i] = NULL;

    rewind(fp);
    for (int i = 0; i < shmcount; i++)
    {
        unsigned long longValue;
        fgets(buffer, sizeof(buffer), fp);
        if (sscanf(buffer, "%d %lx\n", &shmid[i], &longValue) == 2)
        {
            printf("[shmid shmaddress] : %d %#lx\n", shmid[i], longValue);
            shmaddr[i] = sga_attach(shmid[i], longValue);
            if (shmctl(shmid[i], IPC_STAT, &shminfo[i]) == -1)
                perror("shmctl");
        }
    }
    fclose(fp);

    printf("\n");
    for (int i = 0; i < shmcount; i++)
    {
        printf("[%d] shmid: %d shmaddr: %p ownerid: %d createrpid: %d mode: %o size(bytes): %14zu highest_address: %p\n",
               i, shmid[i], shmaddr[i],
               shminfo[i].shm_perm.uid, shminfo[i].shm_cpid, shminfo[i].shm_perm.mode,
               shminfo[i].shm_segsz,
               (void *)((size_t)shmaddr[i] + shminfo[i].shm_segsz));
    }

    unsigned long rawAddr;
    sscanf(argv[1], "%lx", &rawAddr);
    void *addrOfRead = (void *)rawAddr;

    size_t sizeOfRead;
    sscanf(argv[2], "%zu", &sizeOfRead);

    int columns = DEFAULT_NUMOFCOL;
    if (argc >= 4)
    {
        if (sscanf(argv[3], "%d", &columns) <= 0 || columns < 1 || columns > MAX_COLUMNS)
            columns = DEFAULT_NUMOFCOL;
    }

    printf("\ntarget address: %p read size: %zu\n", addrOfRead, sizeOfRead);

    if (!checkSGArange(addrOfRead, sizeOfRead, shmcount, shmaddr, shminfo))
    {
        printf("input address is not accessible: %p %zu\n", addrOfRead, sizeOfRead);
        cleanup(shmaddr, shmcount, shmid, shminfo);
        exit(EXIT_FAILURE);
    }

    printMemoryValues(addrOfRead, sizeOfRead, columns);

    for (int i = 0; i < shmcount; i++)
    {
        if (shmaddr[i] == NULL)
            continue;
        if (shmdt(shmaddr[i]) == -1)
            perror("shmdt");
    }
    free(shmid);
    free(shmaddr);
    free(shminfo);
    return EXIT_SUCCESS;
}

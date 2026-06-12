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

/* ── typed-value helpers ─────────────────────────────────────────── */

static size_t cast_size(CastType t)
{
    switch (t) {
        case TYPE_SHORT:  case TYPE_USHORT:                   return 2;
        case TYPE_INT:    case TYPE_UINT:  case TYPE_FLOAT:   return 4;
        case TYPE_LONG:   case TYPE_ULONG: case TYPE_DOUBLE:  return 8;
    }
    return 8;
}

static void print_typed_value(const unsigned char *ptr, CastType type, OutputFmt fmt)
{
    switch (type) {
        case TYPE_SHORT: {
            int16_t v; memcpy(&v, ptr, 2);
            if      (fmt == FMT_HEX) printf(" 0x%04"  PRIx16, (uint16_t)v);
            else if (fmt == FMT_DEC) printf(" %"       PRId16, v);
            else                     printf(" 0%"      PRIo16, (uint16_t)v);
            break;
        }
        case TYPE_USHORT: {
            uint16_t v; memcpy(&v, ptr, 2);
            if      (fmt == FMT_HEX) printf(" 0x%04"  PRIx16, v);
            else if (fmt == FMT_DEC) printf(" %"       PRIu16, v);
            else                     printf(" 0%"      PRIo16, v);
            break;
        }
        case TYPE_INT: {
            int32_t v; memcpy(&v, ptr, 4);
            if      (fmt == FMT_HEX) printf(" 0x%08"  PRIx32, (uint32_t)v);
            else if (fmt == FMT_DEC) printf(" %"       PRId32, v);
            else                     printf(" 0%"      PRIo32, (uint32_t)v);
            break;
        }
        case TYPE_UINT: {
            uint32_t v; memcpy(&v, ptr, 4);
            if      (fmt == FMT_HEX) printf(" 0x%08"  PRIx32, v);
            else if (fmt == FMT_DEC) printf(" %"       PRIu32, v);
            else                     printf(" 0%"      PRIo32, v);
            break;
        }
        case TYPE_LONG: {
            int64_t v; memcpy(&v, ptr, 8);
            if      (fmt == FMT_HEX) printf(" 0x%016" PRIx64, (uint64_t)v);
            else if (fmt == FMT_DEC) printf(" %"       PRId64, v);
            else                     printf(" 0%"      PRIo64, (uint64_t)v);
            break;
        }
        case TYPE_ULONG: {
            uint64_t v; memcpy(&v, ptr, 8);
            if      (fmt == FMT_HEX) printf(" 0x%016" PRIx64, v);
            else if (fmt == FMT_DEC) printf(" %"       PRIu64, v);
            else                     printf(" 0%"      PRIo64, v);
            break;
        }
        case TYPE_FLOAT: {
            float v; memcpy(&v, ptr, 4);
            if (fmt == FMT_HEX) printf(" %a",  (double)v);
            else                printf(" %g",  (double)v);
            break;
        }
        case TYPE_DOUBLE: {
            double v; memcpy(&v, ptr, 8);
            if (fmt == FMT_HEX) printf(" %a", v);
            else                printf(" %g", v);
            break;
        }
    }
}

static bool parse_type(const char *s, CastType *out)
{
    if (!strcmp(s, "short"))                       { *out = TYPE_SHORT;  return true; }
    if (!strcmp(s, "ushort"))                      { *out = TYPE_USHORT; return true; }
    if (!strcmp(s, "int"))                         { *out = TYPE_INT;    return true; }
    if (!strcmp(s, "uint"))                        { *out = TYPE_UINT;   return true; }
    if (!strcmp(s, "long"))                        { *out = TYPE_LONG;   return true; }
    if (!strcmp(s, "ulong"))                       { *out = TYPE_ULONG;  return true; }
    if (!strcmp(s, "f") || !strcmp(s, "f32"))      { *out = TYPE_FLOAT;  return true; }
    if (!strcmp(s, "f64") || !strcmp(s, "double")) { *out = TYPE_DOUBLE; return true; }
    return false;
}

static bool parse_fmt(const char *s, OutputFmt *out)
{
    if (!strcmp(s, "d") || !strcmp(s, "dec") || !strcmp(s, "10")) { *out = FMT_DEC; return true; }
    if (!strcmp(s, "h") || !strcmp(s, "hex") || !strcmp(s, "16")) { *out = FMT_HEX; return true; }
    if (!strcmp(s, "o") || !strcmp(s, "oct") || !strcmp(s, "8"))  { *out = FMT_OCT; return true; }
    return false;
}

/* ── cleanup ─────────────────────────────────────────────────────── */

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

/* ── sga_attach ──────────────────────────────────────────────────── */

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

/* ── checkSGArange ───────────────────────────────────────────────── */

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

/* ── printMemoryValues ───────────────────────────────────────────── */

void printMemoryValues(const void *start, size_t size, size_t columns, const TypedOpts *opts)
{
    printf("   address        offset[hex]     ");
    for (size_t col = 0; col < columns; col++)
        printf("%02zx ", col);
    printf("|   string value   |\n\n");

    for (size_t i = 0; i < size; i += columns)
    {
        const unsigned char *row = (const unsigned char *)start + i;
        size_t row_len = (i + columns <= size) ? columns : (size - i);

        printf("%#012zx %8zu[%#08zx]   ", (size_t)start + i, i, i);

        for (size_t j = 0; j < columns; j++)
        {
            if (j < row_len) printf("%02x ", row[j]);
            else             printf("   ");
        }

        printf("| ");
        for (size_t j = 0; j < columns; j++)
        {
            if (j < row_len) printf("%c", (row[j] >= 32 && row[j] <= 126) ? (char)row[j] : '.');
            else             printf(" ");
        }
        printf(" |");

        if (opts->enabled)
        {
            size_t tsz = cast_size(opts->type);
            for (size_t j = 0; j + tsz <= row_len; j += tsz)
                print_typed_value(row + j, opts->type, opts->fmt);
        }

        printf("\n");
    }
}

/* ── main ────────────────────────────────────────────────────────── */

static void print_usage(const char *prog)
{
    printf("Usage: %s [-t type] [-f format] address(hex) size(decimal) [columns]\n", prog);
    printf("  -t type   : short|ushort|int|uint|long|ulong|f|f32|f64|double  (default: ulong)\n");
    printf("  -f format : d|dec|10  h|hex|16  o|oct|8                        (default: hex)\n");
}

int main(int argc, char *argv[])
{
    TypedOpts opts = { false, TYPE_ULONG, FMT_HEX };
    bool has_t = false, has_f = false;
    int opt;

    while ((opt = getopt(argc, argv, "t:f:")) != -1)
    {
        switch (opt)
        {
            case 't':
                if (!parse_type(optarg, &opts.type))
                {
                    fprintf(stderr, "unknown type: %s\n", optarg);
                    print_usage(argv[0]);
                    return 1;
                }
                has_t = true;
                break;
            case 'f':
                if (!parse_fmt(optarg, &opts.fmt))
                {
                    fprintf(stderr, "unknown format: %s\n", optarg);
                    print_usage(argv[0]);
                    return 1;
                }
                has_f = true;
                break;
            default:
                print_usage(argv[0]);
                return 1;
        }
    }
    opts.enabled = has_t || has_f;

    if (argc - optind < 2)
    {
        print_usage(argv[0]);
        return 1;
    }

    FILE *fp;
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

    int             *shmid   = malloc(sizeof(int)             * shmcount);
    void           **shmaddr = malloc(sizeof(void *)          * shmcount);
    struct shmid_ds *shminfo = malloc(sizeof(struct shmid_ds) * shmcount);
    if (!shmid || !shmaddr || !shminfo)
    {
        perror("malloc");
        free(shmid); free(shmaddr); free(shminfo);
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
    sscanf(argv[optind], "%lx", &rawAddr);
    void *addrOfRead = (void *)rawAddr;

    size_t sizeOfRead;
    sscanf(argv[optind + 1], "%zu", &sizeOfRead);

    int columns = DEFAULT_NUMOFCOL;
    if (argc - optind >= 3)
    {
        if (sscanf(argv[optind + 2], "%d", &columns) <= 0 || columns < 1 || columns > MAX_COLUMNS)
            columns = DEFAULT_NUMOFCOL;
    }

    printf("\ntarget address: %p read size: %zu\n", addrOfRead, sizeOfRead);

    if (!checkSGArange(addrOfRead, sizeOfRead, shmcount, shmaddr, shminfo))
    {
        printf("input address is not accessible: %p %zu\n", addrOfRead, sizeOfRead);
        cleanup(shmaddr, shmcount, shmid, shminfo);
        exit(EXIT_FAILURE);
    }

    printMemoryValues(addrOfRead, sizeOfRead, columns, &opts);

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

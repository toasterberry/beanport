#include <stdio.h>

extern unsigned int gResults[];
int run_cases(void);

int main(int argc, char **argv)
{
    FILE *file = fopen(argv[1], "wb");
    int count = run_cases();

    return fwrite(gResults, 4, count, file) != count || fclose(file) != 0;
}

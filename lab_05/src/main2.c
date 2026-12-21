#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <string.h>

static float (*integral)(float, float, float);
static float (*square)(float, float);

static int checked_dlclose(void *handle) {
    if (dlclose(handle) != 0) {
        fprintf(stderr, "dlclose: %s\n", dlerror());
        return -1;
    }
    return 0;
}

static void *load_library(const char *path) {
    void *handle = dlopen(path, RTLD_NOW);
    if (!handle) {
        fprintf(stderr, "dlopen: %s\n", dlerror());
        return NULL;
    }

    dlerror();
    void *symbol = dlsym(handle, "SinIntegral");
    const char *error = dlerror();
    if (error || !symbol) {
        fprintf(stderr, "dlsym: %s\n", error ? error : "NULL symbol");
        checked_dlclose(handle);
        return NULL;
    }
    memcpy(&integral, &symbol, sizeof(integral));

    dlerror();
    symbol = dlsym(handle, "Square");
    error = dlerror();
    if (error || !symbol) {
        fprintf(stderr, "dlsym: %s\n", error ? error : "NULL symbol");
        checked_dlclose(handle);
        return NULL;
    }
    memcpy(&square, &symbol, sizeof(square));

    return handle;
}

int main(void) {
    int command, current = 0, result = EXIT_SUCCESS;
    float A, B, e;
    const char *libraries[] = {LIB1, LIB2};
    void *handle = load_library(libraries[current]);
    if (!handle) return EXIT_FAILURE;

    int status;
    while ((status = scanf("%d", &command)) == 1) {
        if (command == 0) {
            if (checked_dlclose(handle) == -1)
                return EXIT_FAILURE;
            current = 1 - current;
            handle = load_library(libraries[current]);
            if (!handle) return EXIT_FAILURE;
            printf("Switched to library %d\n", current + 1);
        } else if (command == 1) {
            if (scanf("%f %f %f", &A, &B, &e) != 3) {
                result = EXIT_FAILURE;
                break;
            }
            printf("%f\n", integral(A, B, e));
        } else if (command == 2) {
            if (scanf("%f %f", &A, &B) != 2) {
                result = EXIT_FAILURE;
                break;
            }
            printf("%f\n", square(A, B));
        } else {
            fprintf(stderr, "Invalid command!\n");
        }
    }

    if (status == 0 || ferror(stdin))
        result = EXIT_FAILURE;
    if (checked_dlclose(handle) == -1)
        result = EXIT_FAILURE;

    return result;
}
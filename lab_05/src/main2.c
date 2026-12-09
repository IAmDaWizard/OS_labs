#include <stdio.h>
#include <dlfcn.h>

#ifdef __APPLE__
#define LIB1 "./libcontract1.dylib"
#define LIB2 "./libcontract2.dylib"
#else
#define LIB1 "./libcontract1.so"
#define LIB2 "./libcontract2.so"
#endif

static float (*integral)(float, float, float);

static float (*square)(float, float);

static void *load_library(const char *path) {
    void *handle = dlopen(path, RTLD_NOW);
    if (!handle) {
        fprintf(stderr, "%s\n", dlerror());
        return NULL;
    }
    integral = (float (*)(float, float, float)) dlsym(handle, "SinIntegral");
    square = (float (*)(float, float)) dlsym(handle, "Square");
    if (!integral || !square) {
        fprintf(stderr, "Cannot load functions!\n");
        dlclose(handle);
        return NULL;
    }
    return handle;
}

int main(void) {
    int command, current = 0;
    float A, B, e;
    const char *libraries[] = {LIB1, LIB2};
    void *handle = load_library(libraries[current]);
    if (!handle) return 1;

    while (scanf("%d", &command) == 1) {
        if (command == 0) {
            dlclose(handle);
            current = 1 - current;
            handle = load_library(libraries[current]);
            if (!handle) return 1;
            printf("Switched to library %d\n", current + 1);
        } else if (command == 1) {
            if (scanf("%f %f %f", &A, &B, &e) != 3) break;
            printf("%f\n", integral(A, B, e));
        } else if (command == 2) {
            if (scanf("%f %f", &A, &B) != 2) break;
            printf("%f\n", square(A, B));
        } else {
            printf("Invalid command!\n");
        }
    }
    dlclose(handle);
    return 0;
}

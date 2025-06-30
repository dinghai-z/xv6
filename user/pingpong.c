#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

int main(int argc, char **argv){
    if(argc != 1){
        printf("Usage: %s <ticks> \n", argv[0]);
        exit(-1);
    }
    int pipe1[2], pipe2[2];
    pipe(pipe1);
    pipe(pipe2);
    if(fork() != 0){
        write(pipe1[1], "1", 1);
        char str[1];
        int ret = read(pipe2[0], str, 1);
        if(ret == 1){
            printf("%d: received pong\n", getpid());
        }
    } else {
        char str[1];
        int ret = read(pipe1[0], str, 1);
        if(ret == 1){
            printf("%d: received ping\n", getpid());
        }
        write(pipe2[1], str, 1);
    }
    exit(0);
}
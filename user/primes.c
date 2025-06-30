#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

void sieve(int pipel[2]){
    int firstNum;
    int ret = read(pipel[0], &firstNum, sizeof(firstNum));
    if(ret == 0){
        close(pipel[0]);
        exit(0);
    }
    int piper[2];
    pipe(piper);
    if(fork() != 0){
        close(piper[0]);
        printf("prime %d\n", firstNum);
        while(1){
            int num;
            int ret = read(pipel[0], &num, sizeof(num));
            if(ret == 0){
                break;
            }
            if(num % firstNum == 0)continue;
            write(piper[1], &num, sizeof(num));
        }
        close(pipel[0]);
        close(piper[1]);
        wait(0);
    } else {
        close(pipel[0]);
        close(piper[1]);
        sieve(piper);
    }
    exit(0);
}

int main(int argc, char **argv){
    if(argc != 1){
        printf("Usage: %s <ticks> \n", argv[0]);
        exit(-1);
    }
    int piper[2];
    pipe(piper);
    if(fork() != 0){
        close(piper[0]);
        int firstNum = 2, lastNum = 35;
        printf("prime %d\n", firstNum);
        for(int i = firstNum; i <= lastNum; i++){
            if(i % firstNum == 0)continue;
            write(piper[1], &i, sizeof(i));
        }
        close(piper[1]);
        wait(0);
    } else {
        close(piper[1]);
        sieve(piper);
    }
    exit(0);
}
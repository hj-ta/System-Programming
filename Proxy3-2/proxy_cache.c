///////////////////////////////////////////////////////////////////////
// File Name : proxy_cache.c                                         //
// Date : 2025 / 06 / 05                                             //
// OS : Ubuntu 20.04.6 LTS 64bits                                    //
// Author : Lee Ho Jung                                              //
// Student ID : 2022202109                                           //
// ----------------------------------------------------------------- //
// Title : System Programming Assignment #3-2                        //
// Description : Implementation of an HTTP proxy server for          //
// the System Programming Lab Assignment 3-2. This program handles   //
// multiple client requests using processes and threads. It uses     //
// semaphores to synchronize access to cache files and creates       //
// a dedicated log thread for writing log entries inside             //
// the critical section. The server prints clear messages to the     //
// terminal when processes and threads are created or exited, such as// 
// *PID# xxxx create the *TID# xx and *TID# xx is exited.It checks   //
// for cache HIT or MISS and records all events in a log file.       //
// Designed for Ubuntu 20.04.6 and built using a Makefile. This code //
// is based on project3-1, with added log thread functionality and   //
// improved terminal messages as required by Assignment 3-2.         //
///////////////////////////////////////////////////////////////////////

#include <arpa/inet.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <openssl/sha.h>
#include <dirent.h>
#include <netinet/in.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>
#include <pwd.h>
#include <netdb.h>
#include <sys/mman.h>
#include <sys/sem.h>
#include <sys/ipc.h>
#include <pthread.h>

#define BUFFSIZE 30000
#define PORTNO 39999
#define WEBPORT 80

static int *childNum;
static int semid;
time_t now, start, end;
pid_t parentProcess;

struct sembuf sem_wait = {0, -1, 0};
struct sembuf sem_signal = {0, 1, 0};

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    char logPath[256];
    char logMsg[512];
} log_args_t;

void* log_handler(void* arg) {
    log_args_t* args = (log_args_t*)arg;
    pthread_mutex_lock(&log_mutex);
    FILE* fp = fopen(args->logPath, "a");
    if (fp) {
        fprintf(fp, "%s", args->logMsg);
        fclose(fp);
    }
    pthread_mutex_unlock(&log_mutex);
    printf("*TID# %ld is exited.\n", pthread_self());
    pthread_exit(NULL);
}

///////////////////////////////////////////////////////////////////////
// getHomeDir                                                        //
// ================================================================= //
// Input: home buffer                                                //
// Purpose: Get user's home directory path                           //
// Return: pointer to home buffer                                    //
///////////////////////////////////////////////////////////////////////
char* getHomeDir(char *home) {
    struct passwd *usr_info = getpwuid(getuid());
    strcpy(home, usr_info->pw_dir);
    return home;
}

///////////////////////////////////////////////////////////////////////
// intHandler                                                        //
// ================================================================= //
// Input: signal                                                     //
// Purpose: Handle SIGINT and log termination time and child count   //
///////////////////////////////////////////////////////////////////////
void intHandler(int signal) {
    if (parentProcess == getpid()) {
        end = time(NULL);
        int totalTime = end - start;
        char logPath[BUFFSIZE];
        char home[BUFFSIZE];
        getHomeDir(home);
        sprintf(logPath, "%s/logfile/logfile.txt", home);
        
        // Wait for semaphore before logging termination
        printf("*PID# %d is waiting for the semaphore.\n", getpid());
        semop(semid, &sem_wait, 1);
        printf("*PID# %d is in the critical zone.\n", getpid());
        
        FILE *fp = fopen(logPath, "a");
        if (fp != NULL) {
            fprintf(fp, "**SERVER** [Terminated] run time: %d sec. #sub process: %d\n", totalTime, *childNum);
            fclose(fp);
        }
        
        printf("*PID# %d exited the critical zone.\n", getpid());
        semop(semid, &sem_signal, 1);
        
        // Remove semaphore
        semctl(semid, 0, IPC_RMID);
    }
    exit(0);
}

///////////////////////////////////////////////////////////////////////
// handler                                                           //
// ================================================================= //
// Purpose: Handle SIGCHLD to prevent zombie processes               //
///////////////////////////////////////////////////////////////////////
void handler() {
    while (waitpid(-1, NULL, WNOHANG) > 0);
}


///////////////////////////////////////////////////////////////////////
// alarmHandler                                                      //
// ================================================================= //
// Input: signal                                                     //
// Purpose: Handle SIGALRM for timeout                               //
///////////////////////////////////////////////////////////////////////
void alarmHandler(int signal) {
    puts("===========No response===========");
    exit(0);
}


///////////////////////////////////////////////////////////////////////
// getIPAddr                                                         //
// ================================================================= //
// Input: hostname                                                   //
// Purpose: Resolve hostname to IP address                           //
// Return: pointer to IP address string                              //
///////////////////////////////////////////////////////////////////////
char* getIPAddr(char *addr) {
    struct hostent* hent;
    char *haddr = NULL;
    if ((hent = gethostbyname(addr)) != NULL) {
        haddr = inet_ntoa(*((struct in_addr*)hent->h_addr_list[0]));
    }
    return haddr;
}


///////////////////////////////////////////////////////////////////////
// sha1_hash                                                         //
// ================================================================= //
// Input: input_url, hashed_url buffer                               //
// Purpose: Generate SHA1 hash for URL                               //
// Return: pointer to hashed_url buffer                              //
///////////////////////////////////////////////////////////////////////
char* sha1_hash(char *input_url, char *hashed_url) {
    unsigned char hashed_160bits[20];
    char hashed_hex[41];
    SHA1((unsigned char*)input_url, strlen(input_url), hashed_160bits);
    for (int i = 0; i < 20; i++)
        sprintf(hashed_hex + i * 2, "%02x", hashed_160bits[i]);
    strcpy(hashed_url, hashed_hex);
    return hashed_url;
}


///////////////////////////////////////////////////////////////////////
// checkCache                                                        //
// ================================================================= //
// Input: cache path, file name                                      //
// Purpose: Check if URL is cached                                   //
// Return: 1 if cached, 0 otherwise                                  //
///////////////////////////////////////////////////////////////////////
int checkCache(char* cachePath, char* fileName) {
    char filePath[BUFFSIZE];
    sprintf(filePath, "%s/%s", cachePath, fileName);
    return access(filePath, F_OK) == 0;
}

///////////////////////////////////////////////////////////////////////
// logHit                                                            //
// ================================================================= //
// Input: file pointer, directory name, file name, URL, time struct  //
// Purpose: Log cache hit with semaphore synchronization             //
///////////////////////////////////////////////////////////////////////
void logHit(FILE *fp, char* dirName, char* fileName, char* url, struct tm *lt) {
    // Critical Section: Log file access
    fprintf(fp, "[HIT]%s/%s-[%d/%02d/%02d, %02d:%02d:%02d]\n",
        dirName, fileName,
        lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
        lt->tm_hour, lt->tm_min, lt->tm_sec);
    fprintf(fp, "[HIT]%s\n", url);
    fflush(fp);
    
    // Simulate processing time to increase chance of concurrent access
    //sleep(1);
    sleep(10);  // extended to simulate concurrency
}

///////////////////////////////////////////////////////////////////////
// logMiss                                                           //
// ================================================================= //
// Input: file pointer, URL, time struct                             //
// Purpose: Log cache miss with semaphore synchronization            //
///////////////////////////////////////////////////////////////////////
void logMiss(FILE *fp, char* url, struct tm *lt) {
    // Critical Section: Log file access
    fprintf(fp, "[MISS]%s-[%d/%02d/%02d, %02d:%02d:%02d]\n",
        url,
        lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
        lt->tm_hour, lt->tm_min, lt->tm_sec);
    fflush(fp);
    
    // Simulate processing time to increase chance of concurrent access
    //sleep(1);
    sleep(10);  // extended to simulate concurrency
}

void respondFromCache(int client_fd, char* filepath) {
    int fd = open(filepath, O_RDONLY);
    if (fd < 0) return;
    char buf[BUFFSIZE];
    int len;
    while ((len = read(fd, buf, BUFFSIZE)) > 0) {
        write(client_fd, buf, len);
    }
    close(fd);
}

int main() {
    struct sockaddr_in server_addr, client_addr, web_addr;
    int socket_fd, client_fd, web_fd, len, fd;
    char home[BUFFSIZE], cachePath[BUFFSIZE], logPath[BUFFSIZE], logDir[BUFFSIZE];
    char buf[BUFFSIZE], request[BUFFSIZE], response[BUFFSIZE];
    char url[BUFFSIZE], hashed_url[BUFFSIZE], dirName[4], fileName[BUFFSIZE];
    union semun sem_union;

    childNum = mmap(NULL, sizeof *childNum, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    *childNum = 0;

    key_t sem_key = PORTNO;
    semid = semget(sem_key, 1, IPC_CREAT | 0666);
    sem_union.val = 1;
    semctl(semid, 0, SETVAL, sem_union);

    signal(SIGCHLD, handler);
    //signal(SIGINT, SIG_IGN);
    signal(SIGINT, intHandler);
    signal(SIGALRM, alarmHandler);

    parentProcess = getpid();
    start = time(NULL);

    getHomeDir(home);
    sprintf(cachePath, "%s/cache", home);
    mkdir(cachePath, 0777);
    sprintf(logDir, "%s/logfile", home);
    mkdir(logDir, 0777);

    socket_fd = socket(PF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    bzero(&server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORTNO);

    bind(socket_fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(socket_fd, 5);

    while (1) {
        socklen_t clen = sizeof(client_addr);
        client_fd = accept(socket_fd, (struct sockaddr*)&client_addr, &clen);
        if (client_fd < 0) continue;

        pid_t pid = fork();
        if (pid == 0) {
            (*childNum)++;
            close(socket_fd);

            int bytes_read = read(client_fd, buf, BUFFSIZE);
            if (bytes_read <= 0) exit(0);
            buf[bytes_read] = '\0';
            strcpy(request, buf);

            char *tok = strtok(buf, " ");
            tok = strtok(NULL, " ");
            strcpy(url, tok);

            if (strstr(url, "favicon.ico") != NULL) exit(0);

            char *hostName = strtok(tok, "/");
            hostName = strtok(NULL, "/");
            char *IPAddr = getIPAddr(hostName);

            sha1_hash(url, hashed_url);
            strncpy(dirName, hashed_url, 3);
            dirName[3] = '\0';
            strcpy(fileName, hashed_url + 3);

            sprintf(cachePath, "%s/cache/%s", home, dirName);
            mkdir(cachePath, 0777);
            sprintf(logPath, "%s/logfile/logfile.txt", home);
            char filePath[BUFFSIZE];
            sprintf(filePath, "%s/%s", cachePath, fileName);

            time(&now);
            struct tm* lt = localtime(&now);

            printf("*PID# %d is waiting for the semaphore.\n", getpid());
            semop(semid, &sem_wait, 1);
            printf("*PID# %d is in the critical zone.\n", getpid());

            log_args_t log_args;
            snprintf(log_args.logPath, sizeof(log_args.logPath), "%s", logPath);
            int isHit = checkCache(cachePath, fileName);  // HIT/MISS 판별
            if (isHit) {
                snprintf(log_args.logMsg, sizeof(log_args.logMsg),
                "[HIT]%s/%s-[%d/%02d/%02d, %02d:%02d:%02d]\n[HIT]%s\n",
                dirName, fileName,
                lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
                lt->tm_hour, lt->tm_min, lt->tm_sec,
                url);
            } else {
                snprintf(log_args.logMsg, sizeof(log_args.logMsg),
                "[MISS]%s-[%d/%02d/%02d, %02d:%02d:%02d]\n",
                url,
                lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
                lt->tm_hour, lt->tm_min, lt->tm_sec);
            }

            pthread_t log_thread;
            pthread_create(&log_thread, NULL, log_handler, (void*)&log_args);
            printf("*PID# %d create the *TID# %ld\n", getpid(), log_thread);
            pthread_join(log_thread, NULL);

            printf("*PID# %d exited the critical zone.\n", getpid());
            semop(semid, &sem_signal, 1);

            if (isHit) {
                respondFromCache(client_fd, filePath);
            } else {
                web_fd = socket(PF_INET, SOCK_STREAM, 0);
                bzero(&web_addr, sizeof(web_addr));
                web_addr.sin_family = AF_INET;
                web_addr.sin_addr.s_addr = inet_addr(IPAddr);
                web_addr.sin_port = htons(WEBPORT);

                connect(web_fd, (struct sockaddr*)&web_addr, sizeof(web_addr));
                write(web_fd, request, strlen(request));
                alarm(10);
                fd = open(filePath, O_WRONLY | O_CREAT | O_TRUNC, 0644);

                while ((len = read(web_fd, response, BUFFSIZE)) > 0) {
                    alarm(0);
                    write(client_fd, response, len);
                    write(fd, response, len);
                }

                close(fd);
                close(web_fd);
            }

            close(client_fd);
            exit(0);
        }
        close(client_fd);
    }
    close(socket_fd);
    semctl(semid, 0, IPC_RMID);
    return 0;
}


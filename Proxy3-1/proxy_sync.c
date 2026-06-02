///////////////////////////////////////////////////////////////////////
// File Name : proxy_sync.c                                          //
// Date : 2025 / 05 / 29                                             //
// OS : Ubuntu 20.04.6 LTS 64bits                                    //
// Author : Lee Ho Jung                                              //
// Student ID : 2022202109                                           //
// ----------------------------------------------------------------- //
// Title : System Programming Assignment #3-1 (proxy server sync)    //
// Description : Semaphore-based synchronized proxy server that      //
// handles concurrent access to log file using semaphore for        //
// mutual exclusion and prevents race conditions.                    //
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

#define BUFFSIZE 30000
#define PORTNO 39999
#define WEBPORT 80

static int *childNum;
static int semid;
time_t now, start, end;
pid_t parentProcess;

//
static int firstSleepDone = 0;

// Semaphore operation structures
struct sembuf sem_wait = {0, -1, 0};  // P operation (wait)
struct sembuf sem_signal = {0, 1, 0}; // V operation (signal)

// Union for semctl operation
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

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
    
    if (access(filePath, F_OK) == 0) {
        return 1; // File exists
    }
    return 0;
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

///////////////////////////////////////////////////////////////////////
// respondFromCache                                                  //
// ================================================================= //
// Input: client file descriptor, cache file path                    //
// Purpose: Send cached response to client                           //
///////////////////////////////////////////////////////////////////////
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

///////////////////////////////////////////////////////////////////////
// handler                                                           //
// ================================================================= //
// Purpose: Handle SIGCHLD to prevent zombie processes               //
///////////////////////////////////////////////////////////////////////
void handler() {
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

int main() {
    struct sockaddr_in server_addr, client_addr, web_addr;
    int socket_fd, client_fd, web_fd, len, fd;
    char home[BUFFSIZE], cachePath[BUFFSIZE], logPath[BUFFSIZE], logDir[BUFFSIZE];
    char buf[BUFFSIZE], request[BUFFSIZE], response[BUFFSIZE];
    char url[BUFFSIZE], hashed_url[BUFFSIZE], dirName[4], fileName[BUFFSIZE];
    struct tm *lt;
    union semun sem_union;

    // Shared memory for child process count
    childNum = mmap(NULL, sizeof *childNum, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    *childNum = 0;

    // Create semaphore for log file synchronization
    key_t sem_key = PORTNO; // Use port number as semaphore key
    semid = semget(sem_key, 1, IPC_CREAT | 0666);
    if (semid == -1) {
        perror("semget() failed");
        exit(1);
    }

    // Initialize semaphore value to 1 (binary semaphore)
    sem_union.val = 1;
    if (semctl(semid, 0, SETVAL, sem_union) == -1) {
        perror("semctl() failed");
        exit(1);
    }

    // Set up signal handlers
    signal(SIGCHLD, handler);
    signal(SIGINT, intHandler);
    signal(SIGALRM, alarmHandler);

    // Record parent process ID and start time
    parentProcess = getpid();
    start = time(NULL);

    // Set up cache and log directories
    getHomeDir(home);
    sprintf(cachePath, "%s/cache", home);
    mkdir(cachePath, 0777);
    
    sprintf(logDir, "%s/logfile", home);
    mkdir(logDir, 0777);
    sprintf(logPath, "%s/logfile/logfile.txt", logDir);

    // Create socket for proxy server
    socket_fd = socket(PF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        perror("socket() error");
        exit(1);
    }

    // Set socket options
    int opt = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Configure server address
    bzero(&server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORTNO);

    // Bind and listen
    if (bind(socket_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind() error");
        exit(1);
    }
    
    if (listen(socket_fd, 5) < 0) {
        perror("listen() error");
        exit(1);
    }
    
    printf("Proxy server started. Waiting for connections on port %d...\n", PORTNO);
    printf("Semaphore created with key: %d\n", sem_key);

    // Main server loop
    while (1) {
        socklen_t clen = sizeof(client_addr);
        client_fd = accept(socket_fd, (struct sockaddr*)&client_addr, &clen);
        if (client_fd < 0) {
            perror("accept() error");
            continue;
        }

        // Fork a child process to handle the client
        pid_t pid = fork();
        if (pid == 0) { // Child process
            (*childNum)++;
            close(socket_fd); // Close the listening socket in child

            // Read client request
            int bytes_read = read(client_fd, buf, BUFFSIZE);
            if (bytes_read <= 0) {
                close(client_fd);
                exit(0);
            }
            buf[bytes_read] = '\0';
            strcpy(request, buf);

            // Parse URL from request
            char *tok = strtok(buf, " ");
            if (tok == NULL) {
                close(client_fd);
                exit(0);
            }
            tok = strtok(NULL, " ");
            if (tok == NULL) {
                close(client_fd);
                exit(0);
            }
            strcpy(url, tok);

            ////////////

            // Ignore favicon.ico requests
            if (strstr(url, "favicon.ico") != NULL) {
                close(client_fd);
                exit(0);
            }

            // Extract hostname from URL
            char *hostName = strtok(tok, "/");
            hostName = strtok(NULL, "/");
            if (hostName == NULL) {
                close(client_fd);
                exit(0);
            }
            char *IPAddr = getIPAddr(hostName);
            if (IPAddr == NULL) {
                close(client_fd);
                exit(0);
            }

            // Create cache file path
            sha1_hash(url, hashed_url);
            strncpy(dirName, hashed_url, 3);
            dirName[3] = '\0';
            strcpy(fileName, hashed_url + 3);

            // Set up paths
            sprintf(cachePath, "%s/cache/%s", home, dirName);
            mkdir(cachePath, 0777);
            
            sprintf(logPath, "%s/logfile/logfile.txt", home);
            
            char filePath[BUFFSIZE];
            sprintf(filePath, "%s/%s", cachePath, fileName);

            // Get current time
            time(&now);
            lt = localtime(&now);
            
            // CRITICAL SECTION: Log file access with semaphore protection
            printf("*PID# %d is waiting for the semaphore.\n", getpid());
            semop(semid, &sem_wait, 1); // P operation - wait for semaphore
            printf("*PID# %d is in the critical zone.\n", getpid());
            
            // Open log file
            FILE *fp = fopen(logPath, "a");
            if (fp == NULL) {
                perror("Failed to open log file");
                printf("*PID# %d exited the critical zone.\n", getpid());
                semop(semid, &sem_signal, 1); // V operation - release semaphore
                close(client_fd);
                exit(1);
            }

            // Check if URL is in cache and log accordingly
            if (checkCache(cachePath, fileName)) {
                logHit(fp, dirName, fileName, url, lt);
                fclose(fp);
                
                printf("*PID# %d exited the critical zone.\n", getpid());
                semop(semid, &sem_signal, 1); // V operation - release semaphore
                
                respondFromCache(client_fd, filePath);
            } else {
                logMiss(fp, url, lt);
                fclose(fp);
                
                printf("*PID# %d exited the critical zone.\n", getpid());
                semop(semid, &sem_signal, 1); // V operation - release semaphore
                
                // Create socket for web server
                web_fd = socket(PF_INET, SOCK_STREAM, 0);
                if (web_fd < 0) {
                    perror("socket() error for web server");
                    close(client_fd);
                    exit(1);
                }

                // Configure web server address
                bzero(&web_addr, sizeof(web_addr));
                web_addr.sin_family = AF_INET;
                web_addr.sin_addr.s_addr = inet_addr(IPAddr);
                web_addr.sin_port = htons(WEBPORT);

                // Connect to web server
                if (connect(web_fd, (struct sockaddr*)&web_addr, sizeof(web_addr)) < 0) {
                    perror("connect() error");
                    close(web_fd);
                    close(client_fd);
                    exit(1);
                }

                // Forward request to web server
                write(web_fd, request, strlen(request));
                
                // Set alarm for timeout
                alarm(10);

                // Open cache file
                fd = open(filePath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) {
                    perror("open() error for cache file");
                    alarm(0);
                    close(web_fd);
                    close(client_fd);
                    exit(1);
                }

                // Read response from web server and forward to client
                while ((len = read(web_fd, response, BUFFSIZE)) > 0) {
                    alarm(0); // Cancel alarm after receiving response
                    write(client_fd, response, len);
                    write(fd, response, len);
                }
                
                // Close file descriptors
                close(fd);
                close(web_fd);
            }
            
            // Clean up and exit child
            close(client_fd);
            exit(0);
        } else if (pid < 0) { // Fork error
            perror("fork() error");
        }
        
        // Parent closes the client socket
        close(client_fd);
    }
    
    // Close server socket and cleanup semaphore (this never executes in normal operation)
    close(socket_fd);
    semctl(semid, 0, IPC_RMID);
    return 0;
}


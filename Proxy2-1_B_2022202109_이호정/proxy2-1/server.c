///////////////////////////////////////////////////////////////////////
// File Name : server.c                                              //
// Date      : 2025/05/01                                            //
// OS        : Ubuntu 16.04 LTS 64bits                               //
// Author    : Lee Ho Jung                                           //
// ----------------------------------------------------------------- //
// Title     : System Programming Assignment #2-1 (proxy server)     //
// Description : Accepts client connections, receives URL requests,  //
//               and returns HIT or MISS based on cache.             //
//               Caches results and logs all events to logfile.      //
//                                                                   //
// Input  : URL string from client via socket                        //
// Output : HIT or MISS sent back to client, logs written to file   //
///////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>
#include <pwd.h>
#include <dirent.h>
#include <openssl/sha.h>
#include <signal.h>

#define BUFFSIZE 1024
#define PORTNO 40000

///////////////////////////////////////////////////////////////////////
// getHomeDir()
// ================================================================= //
// Returns the current user's home directory path                    //
///////////////////////////////////////////////////////////////////////
char *getHomeDir(char *home) {
    struct passwd *usr_info = getpwuid(getuid());
    strcpy(home, usr_info->pw_dir);
    return home;
}

///////////////////////////////////////////////////////////////////////
// sha1_hash()
// ================================================================= //
// Hashes the input URL using SHA-1 and stores hex string to output //
///////////////////////////////////////////////////////////////////////
char *sha1_hash(const char *input_url, char *hashed_url) {
    unsigned char hashed_160bits[20];
    for (int i = 0; i < 20; i++) hashed_160bits[i] = 0;
    SHA1((unsigned char *)input_url, strlen(input_url), hashed_160bits);
    for (int i = 0; i < 20; i++)
        sprintf(hashed_url + i * 2, "%02x", hashed_160bits[i]);
    hashed_url[40] = '\0';
    return hashed_url;
}

///////////////////////////////////////////////////////////////////////
// check_cache_hit()
// ================================================================= //
// Returns 1 if the cache file exists for the given hashed URL       //
// path: ~/cache/<dirName>/<fileName>                                //
///////////////////////////////////////////////////////////////////////
int check_cache_hit(const char *home, const char *dirName, const char *fileName) {
    char path[BUFFSIZE];
    snprintf(path, sizeof(path), "%s/cache/%s/%s", home, dirName, fileName);
    return access(path, F_OK) == 0;
}

///////////////////////////////////////////////////////////////////////
// create_cache_file()
// ================================================================= //
// Creates directory and empty file for the given hashed URL         //
///////////////////////////////////////////////////////////////////////
void create_cache_file(const char *home, const char *dirName, const char *fileName) {
    char dirPath[BUFFSIZE], filePath[BUFFSIZE];
    snprintf(dirPath, sizeof(dirPath), "%s/cache/%s", home, dirName);
    mkdir(dirPath, 0777);
    snprintf(filePath, sizeof(filePath), "%s/%s", dirPath, fileName);
    FILE *fp = fopen(filePath, "w");
    if (fp) fclose(fp);
}

///////////////////////////////////////////////////////////////////////
// log_hit()
// ================================================================= //
// Logs a HIT result to logfile with timestamp and PID               //
///////////////////////////////////////////////////////////////////////
void log_hit(const char *logPath, const char *dirName, const char *fileName, const char *input, struct tm *ltp) {
    FILE *fp = fopen(logPath, "a");
    fprintf(fp, "[Hit] ServerPID : %d | %s/%s-[%d/%d/%d, %d:%d:%d]\n",
            getpid(), dirName, fileName,
            ltp->tm_year + 1900, ltp->tm_mon + 1, ltp->tm_mday,
            ltp->tm_hour, ltp->tm_min, ltp->tm_sec);
    fprintf(fp, "[Hit]%s\n", input);
    fclose(fp);
}

///////////////////////////////////////////////////////////////////////
// log_miss()
// ================================================================= //
// Logs a MISS result to logfile with timestamp and PID              //
///////////////////////////////////////////////////////////////////////
void log_miss(const char *logPath, const char *input, struct tm *ltp) {
    FILE *fp = fopen(logPath, "a");
    fprintf(fp, "[Miss] ServerPID : %d | %s-[%d/%d/%d, %d:%d:%d]\n",
            getpid(), input,
            ltp->tm_year + 1900, ltp->tm_mon + 1, ltp->tm_mday,
            ltp->tm_hour, ltp->tm_min, ltp->tm_sec);
    fclose(fp);
}

///////////////////////////////////////////////////////////////////////
// handler()
// ================================================================= //
// Signal handler to clean up zombie processes                       //
///////////////////////////////////////////////////////////////////////
void handler() {
    int status;
    while (waitpid(-1, &status, WNOHANG) > 0);
}

///////////////////////////////////////////////////////////////////////
// main()
// ================================================================= //
// Initializes server socket, accepts client connections,            //
// forks child process for each client, and handles HIT/MISS logic   //
///////////////////////////////////////////////////////////////////////
int main() {
    struct sockaddr_in server_addr, client_addr;
    int socket_fd, client_fd, len;
    char input_url[BUFFSIZE], hashed_url[41], dirName[4], fileName[41];
    char home[BUFFSIZE], logDir[BUFFSIZE], logPath[BUFFSIZE];
    int hitCount = 0, missCount = 0;
    time_t start, end;
    struct tm *ltp;

    // Setup home path and directory paths
    getHomeDir(home);
    snprintf(logDir, sizeof(logDir), "%s/logfile", home);
    snprintf(logPath, sizeof(logPath), "%s/logfile.txt", logDir);
    mkdir(logDir, 0777);
    char cacheDir[BUFFSIZE];
    snprintf(cacheDir, sizeof(cacheDir), "%s/cache", home);
    mkdir(cacheDir, 0777);

    // Create server socket
    socket_fd = socket(PF_INET, SOCK_STREAM, 0);
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORTNO);

    bind(socket_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
    listen(socket_fd, 5);
    signal(SIGCHLD, (void *)handler);

    // Main server loop
    while (1) {
        len = sizeof(client_addr);
        client_fd = accept(socket_fd, (struct sockaddr *)&client_addr, &len);
        start = time(NULL);

        if (fork() == 0) { // child process (sub server)
            close(socket_fd);
            printf("[%s:%d] client was connected.\n",
                   inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

            // Client request loop
            while (1) {
                memset(input_url, 0, BUFFSIZE);
                int r = read(client_fd, input_url, BUFFSIZE);
                if (r <= 0) break;

                input_url[strcspn(input_url, "\n")] = '\0';
                time_t now = time(NULL);
                ltp = localtime(&now);

                // If client sends "bye", terminate this process
                if (strcmp(input_url, "bye") == 0) {
                    end = time(NULL);
                    FILE *fp = fopen(logPath, "a");
                    fprintf(fp, "[Terminated] ServerPID : %d | run time: %ld sec. #request hit : %d, miss : %d\n",
                            getpid(), end - start, hitCount, missCount);
                    fclose(fp);
                    break;
                }

                // SHA1 hash and directory split
                sha1_hash(input_url, hashed_url);
                strncpy(dirName, hashed_url, 3);
                dirName[3] = '\0';
                strcpy(fileName, hashed_url + 3);

                char result[10] = {0};
                if (check_cache_hit(home, dirName, fileName)) {
                    log_hit(logPath, dirName, fileName, input_url, ltp);
                    strcpy(result, "HIT\n");
                    hitCount++;
                } else {
                    create_cache_file(home, dirName, fileName);
                    log_miss(logPath, input_url, ltp);
                    strcpy(result, "MISS\n");
                    missCount++;
                }

                write(client_fd, result, strlen(result));
            }

            printf("[%s:%d] client was disconnected.\n",
                   inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
            close(client_fd);
            exit(0);
        }

        close(client_fd); // close parent-side fd
    }

    close(socket_fd);
    return 0;
}


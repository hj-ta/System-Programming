////////////////////////////////////////////////////////////////////////////////////////////////////
// File Name : proxy_cache.c                                                                      //
// Date : 2025/05/15                                                                              //
// OS : Ubuntu 20.04.6 LTS 64bits                                                                 //
// Author : Lee Ho Jung                                                                           //
// Student ID : 2022202109                                                                        //
// Title : System Programming Assignment #2-3                                                     //
// Description : Fork-based proxy server using SHA1-based directory cache and logging system.     //
////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <pwd.h>
#include <dirent.h>
#include <openssl/sha.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>

#define PORT 39999
#define BUFSIZE 8192
#define WEBPORT 80

//////////////////////////////////////////////////////////////////////
// Function : sigchld_handler                                       //
// Purpose  : Reaps zombie child processes to prevent resource leaks//
// Input    : int signo - signal number                             //
//////////////////////////////////////////////////////////////////////
void sigchld_handler(int signo) {
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

//////////////////////////////////////////////////////////////////////////
// Function : sigalrm_handler                                           //
// Purpose  : Handles timeout when no response is received in 10 seconds//
// Input    : int signo - signal number                                 //
//////////////////////////////////////////////////////////////////////////
void sigalrm_handler(int signo) {
    puts("[Proxy] 응답 없음 (Timeout)");
    exit(0);
}

////////////////////////////////////////////////////////////////////
// Function : get_home_dir                                        //
// Purpose  : Returns the current user's home directory path      //
// Input    : char* home - buffer to store the home directory     //
// Return   : Pointer to home string                              //
////////////////////////////////////////////////////////////////////
char* get_home_dir(char* home) {
    struct passwd* pw = getpwuid(getuid());
    strcpy(home, pw->pw_dir);
    return home;
}

////////////////////////////////////////////////////////////////////
// Function : get_ip_addr
// Purpose  : Resolves hostname to IP address string
// Input    : char* hostname - domain name
// Return   : Pointer to resolved IP string, or NULL if failed
////////////////////////////////////////////////////////////////////
char* get_ip_addr(char* hostname) {
    struct hostent* hent = gethostbyname(hostname);
    static char haddr[INET_ADDRSTRLEN];
    if (hent && hent->h_addr_list[0]) {
        strcpy(haddr, inet_ntoa(*(struct in_addr*)hent->h_addr_list[0]));
        return haddr;
    }
    return NULL;
}

////////////////////////////////////////////////////////////////////
// Function : sha1_hash
// Purpose  : Computes SHA1 hash of input URL into hexadecimal string
// Input    : const char* input_url - input string
//            char* hashed_url - buffer to store 40-char hex result
// Return   : Pointer to hashed_url
////////////////////////////////////////////////////////////////////
char* sha1_hash(const char* input_url, char* hashed_url) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1((unsigned char*)input_url, strlen(input_url), hash);
    for (int i = 0; i < SHA_DIGEST_LENGTH; i++)
        sprintf(hashed_url + (i * 2), "%02x", hash[i]);
    hashed_url[40] = '\0';
    return hashed_url;
}

////////////////////////////////////////////////////////////////////
// Function : is_cache_hit
// Purpose  : Checks whether cache file exists
// Input    : char* path - full file path
// Return   : 1 if exists, 0 otherwise
////////////////////////////////////////////////////////////////////
int is_cache_hit(char* path) {
    return access(path, F_OK) == 0;
}

////////////////////////////////////////////////////////////////////
// Function : write_log
// Purpose  : Appends HIT/MISS/Terminated info to logfile with timestamp
// Input    : const char* type - log type (Hit/Miss/Terminated)
//            const char* url - requested URL
//            const char* filepath - cached file path
//            struct tm* ltp - time info
////////////////////////////////////////////////////////////////////
void write_log(const char* type, const char* url, const char* filepath, struct tm* ltp) {
    char log_path[BUFSIZE];
    char home[BUFSIZE];
    get_home_dir(home);
    sprintf(log_path, "%s/logfile", home);
    mkdir(log_path, 0777);
    strcat(log_path, "/logfile.txt");

    FILE* log_fp = fopen(log_path, "a");
    if (!log_fp) return;

    fprintf(log_fp, "[%s] ServerPID : %d | %s - [%04d/%02d/%02d, %02d:%02d:%02d]\n",
            type, getpid(), filepath,
            ltp->tm_year + 1900, ltp->tm_mon + 1, ltp->tm_mday,
            ltp->tm_hour, ltp->tm_min, ltp->tm_sec);
    fprintf(log_fp, "[%s] %s\n", type, url);
    fclose(log_fp);
}

////////////////////////////////////////////////////////////////////
// Function : main
// Purpose  : Entry point for proxy server. Accepts client requests
//            and handles HIT/MISS and SIGALRM logic
////////////////////////////////////////////////////////////////////
int main() {
    int listen_fd, client_fd;
    struct sockaddr_in serv_addr, cli_addr;
    socklen_t cli_len = sizeof(cli_addr);

    signal(SIGCHLD, sigchld_handler);

    listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    serv_addr.sin_port = htons(PORT);

    bind(listen_fd, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
    listen(listen_fd, 10);
    printf("[Proxy] Listening on port %d...\n", PORT);

    while (1) {
        client_fd = accept(listen_fd, (struct sockaddr*)&cli_addr, &cli_len);
        if (client_fd < 0) continue;

        pid_t pid = fork();
        if (pid == 0) {
            close(listen_fd);
            signal(SIGALRM, sigalrm_handler);

            char buf[BUFSIZE] = {0};
            read(client_fd, buf, BUFSIZE - 1);

            char url[BUFSIZE] = {0}, host[BUFSIZE] = {0};
            sscanf(strstr(buf, "GET "), "GET %s", url);
            sscanf(strstr(buf, "Host:"), "Host: %s", host);

            char hashed[41], dir[4], file[41], filepath[BUFSIZE];
            sha1_hash(url, hashed);
            strncpy(dir, hashed, 3); dir[3] = '\0';
            strcpy(file, hashed + 3);

            char home[BUFSIZE];
            get_home_dir(home);
            sprintf(filepath, "%s/cache/%s", home, dir);
            mkdir(filepath, 0777);
            strcat(filepath, "/");
            strcat(filepath, file);

            time_t now = time(NULL);
            struct tm* ltp = localtime(&now);

            if (is_cache_hit(filepath)) {
                FILE* fp = fopen(filepath, "r");
                if (fp) {
                    char cache_data[BUFSIZE] = {0};
                    fread(cache_data, 1, BUFSIZE, fp);
                    write(client_fd, cache_data, strlen(cache_data));
                    fclose(fp);
                }
                printf("[Proxy] Cache HIT: %s\n", host);
                write_log("Hit", url, filepath, ltp);
            } else {
                printf("[Proxy] Cache MISS: %s\n", host);
                write_log("Miss", url, filepath, ltp);

                int serv_fd = socket(AF_INET, SOCK_STREAM, 0);
                struct sockaddr_in web_addr;
                memset(&web_addr, 0, sizeof(web_addr));
                web_addr.sin_family = AF_INET;
                web_addr.sin_port = htons(WEBPORT);

                char* ip = get_ip_addr(host);
                if (!ip) exit(1);
                inet_pton(AF_INET, ip, &web_addr.sin_addr);

                if (connect(serv_fd, (struct sockaddr*)&web_addr, sizeof(web_addr)) < 0) exit(1);
                write(serv_fd, buf, strlen(buf));

                alarm(10);
                //sleep(12); // for SIGALRM test

                char resp[BUFSIZE] = {0};
                int len = read(serv_fd, resp, BUFSIZE - 1);
                if (len > 0) {
                    alarm(0);
                    write(client_fd, resp, len);

                    FILE* fp = fopen(filepath, "w");
                    if (fp) {
                        fwrite(resp, 1, len, fp);
                        fclose(fp);
                    }
                }
                close(serv_fd);
            }

            write_log("Terminated", url, filepath, ltp);
            close(client_fd);
            exit(0);
        } else {
            close(client_fd);
        }
    }
    return 0;
}


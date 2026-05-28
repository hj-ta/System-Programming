//////////////////////////////////////////////////////////////////////
// File Name : proxy_cache.c                                        //
// Date      : 2025/05/08                                           //
// OS        : Ubuntu 20.04 LTS 64bits                              //
// Author    : Lee Ho Jung                                          //
// Student ID: 2022202109                                           //
// -----------------------------------------------------------------//
// Title     : System Programming Assignment #2-2 (proxy server)    //
// Description : Fork-based proxy server that handles HTTP requests //
//               and uses hash-based caching.                       //
//////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <pwd.h>
#include <dirent.h>
#include <openssl/sha.h>

#define PORT 39999
#define BUFSIZE 8192
#define STUDENT_ID "kw2022202109"

///////////////////////////////////////////////////////////////////////
// Function : sha1_hash
// ===================================================================
// Input : url - input URL string
//         hashed_url - buffer to store the SHA1 hash in hex
// Output : hashed_url - hashed 40-character string
// Purpose : Convert the input URL to a SHA1 hash in hex format
///////////////////////////////////////////////////////////////////////
char* sha1_hash(const char* url, char* hashed_url) {
    unsigned char hash[20];
    SHA1((unsigned char*)url, strlen(url), hash);
    for (int i = 0; i < 20; i++)
        sprintf(hashed_url + (i * 2), "%02x", hash[i]);
    hashed_url[40] = '\0';
    return hashed_url;
}

///////////////////////////////////////////////////////////////////////
// Function : get_home_dir
// ===================================================================
// Input : home - buffer to store the path
// Output : home - user's home directory path
// Purpose : Retrieves current user's home directory path
///////////////////////////////////////////////////////////////////////
char* get_home_dir(char* home) {
    struct passwd* pw = getpwuid(getuid());
    strcpy(home, pw->pw_dir);
    return home;
}

///////////////////////////////////////////////////////////////////////
// Function : extract_host
// ===================================================================
// Input : request - HTTP request message
//         host - buffer to store the extracted hostname
// Output : 0 on success, -1 on failure
// Purpose : Parses Host field from HTTP header
///////////////////////////////////////////////////////////////////////
int extract_host(char* request, char* host) {
    char* p = strstr(request, "Host:");
    if (!p) return -1;
    p += 5;
    while (*p == ' ') p++;
    sscanf(p, "%s", host);
    return 0;
}

///////////////////////////////////////////////////////////////////////
// Function : sigchld_handler
// ===================================================================
// Purpose : Handles SIGCHLD to prevent zombie processes
///////////////////////////////////////////////////////////////////////
void sigchld_handler(int signo) {
    while (waitpid(-1, NULL, WNOHANG) > 0);
}

int main() {
    int server_fd, client_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len;
    char buffer[BUFSIZE];
    char request_all[BUFSIZE * 2] = {0};
    char home[BUFSIZE];
    char cache_path[BUFSIZE], dir_name[4], file_name[41];

    get_home_dir(home);
    sprintf(cache_path, "%s/cache", home);
    mkdir(cache_path, 0777);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(PORT);

    bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_fd, 5);

    signal(SIGCHLD, sigchld_handler);

    while (1) {
        client_len = sizeof(client_addr);
        client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);

        if (fork() == 0) {
            close(server_fd);
            memset(buffer, 0, BUFSIZE);
            memset(request_all, 0, BUFSIZE * 2);

            printf("[%s : %d] client was connected\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
            puts("====================================");

            int r;
            while ((r = read(client_fd, buffer, BUFSIZE - 1)) > 0) {
                buffer[r] = '\0';
                strcat(request_all, buffer);
                if (strstr(request_all, "\r\n\r\n")) break;
            }

            printf("%s", request_all);
            puts("====================================");

            char host[BUFSIZE];
            if (extract_host(request_all, host) == -1) {
                close(client_fd);
                exit(1);
            }

            char hashed_url[41];
            sha1_hash(host, hashed_url);
            strncpy(dir_name, hashed_url, 3);
            dir_name[3] = '\0';
            strcpy(file_name, hashed_url + 3);

            char dir_path[BUFSIZE], file_path[BUFSIZE];
            sprintf(dir_path, "%s/%s", cache_path, dir_name);
            sprintf(file_path, "%s/%s", dir_path, file_name);

            mkdir(dir_path, 0777);
            FILE* fp = fopen(file_path, "r");
            char hit_or_miss[10];
            if (fp) {
                fclose(fp);
                strcpy(hit_or_miss, "HIT");
            } else {
                fp = fopen(file_path, "w");
                if (fp) fclose(fp);
                strcpy(hit_or_miss, "MISS");
            }

            char response[BUFSIZE];
            sprintf(response, "%s\n%s:%d\nhttp://%s/\n%s\n",
                    hit_or_miss,
                    inet_ntoa(client_addr.sin_addr),
                    ntohs(client_addr.sin_port),
                    host,
                    STUDENT_ID);

            char http_response[BUFSIZE];
            int content_len = strlen(response);

            sprintf(http_response,
                    "HTTP/1.0 200 OK\r\n"
                    "Content-Type: text/plain\r\n"
                    "Content-Length: %d\r\n"
                    "\r\n"
                    "%s", content_len, response);

            write(client_fd, http_response, strlen(http_response));
            printf("[%s : %d] client was disconnected\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
            close(client_fd);
            exit(0);
        }
        close(client_fd);
    }
    close(server_fd);
    return 0;
}


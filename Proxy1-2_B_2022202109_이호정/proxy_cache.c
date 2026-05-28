///////////////////////////////////////////////////////////////////////////////
// Filename   : proxy_cache.c                                                 //
// Date       : 2025/04/10                                                    //
// Version    : 1.0                                                           //
// OS         : Linux Ubuntu 16.04 LTS 64bits                                 //
// Subject    : System Programming (Proxy Assignment #1-2)                    //
// Author     : Lee Ho Jung                                                   //
// Student ID : 2022202109                                                    //
// ---------------------------------------------------------------------------//
// Title :  System Programming Assignment #1-2 (proxy server)                  //
// Description :  This program implements a simple proxy server that caches   //
//                URLs using SHA-1 hashing. It creates a directory structure  //
//                based on the hash of the URL and logs hits and misses.      //
//                The program runs until the user types "bye".                //
//                                                                            // 
////////////////////////////////////////////////////////////////////////////////




#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <openssl/sha.h>
#include <sys/types.h>
#include <unistd.h>
#include <pwd.h>
#include <time.h>

////////////////////////////////////////////////////////////////////////////////
// sha1_hash()
// ========================================================================== //
// Input  : char *input_url -> URL string to hash                            //
//          char *hashed_url -> buffer to store hashed hex string            //
// Output : char *           -> pointer to the hashed_url                    //
// Purpose: Computes SHA-1 hash of the input URL and converts it to hex.     //
////////////////////////////////////////////////////////////////////////////////


char *sha1_hash(char *input_url, char *hashed_url) {
    unsigned char hashed_160bits[20];
    char hashed_hex[41];
    int i;

    SHA1((const unsigned char *)input_url, strlen(input_url), hashed_160bits); // Hash the URL

    for(i = 0; i < sizeof(hashed_160bits); i++) // Convert to hex string
        sprintf(hashed_hex + i*2, "%02x", hashed_160bits[i]);

    strcpy(hashed_url, hashed_hex); // Copy hex string into output buffer
    return hashed_url;
}

////////////////////////////////////////////////////////////////////////////////
// getHomeDir()
// ========================================================================== //
// Input  : char *home -> buffer to store user's home directory path         //
// Output : char *       -> pointer to the home buffer                       //
// Purpose: Retrieves the current user's home directory using getpwuid().    //
////////////////////////////////////////////////////////////////////////////////

char *getHomeDir(char *home) {
    struct passwd *usr_info = getpwuid(getuid()); // Get user info
    strcpy(home, usr_info->pw_dir); // Store home path
    return home;
}

////////////////////////////////////////////////////////////////////////////////
// access()
// ========================================================================== //
// Input : const char *pathname, int mode                                    //
// Output: int -> 0 if file exists, -1 otherwise                             //
// Purpose: Checks whether the cache file already exists (HIT or MISS).      //
////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////
// time()
// ========================================================================== //
// Input : time_t *t -> NULL or pointer to time_t                            //
// Output: time_t -> current time (seconds since Epoch)                      //
// Purpose: Gets end time to calculate total runtime of the program.          //
////////////////////////////////////////////////////////////////////////////////



int main() {
    char input_url[1024];
    char hashed_url[41];
    char home[1024];
    int total_requests = 0; // Total input count
    int hit_count = 0; // Hit counter
    int miss_count = 0; // Miss counter

    time_t start = time(NULL); // Start time

    getHomeDir(home); // Get user's home directory

    char logdir[1024];
    sprintf(logdir, "%s/logfile", home); // ~/logfile
    mkdir(logdir, 0777); // Create log dir if not exists

    char logpath[1024];
    sprintf(logpath, "%s/logfile.txt", logdir); // ~/logfile/logfile.txt

    while (1) {
        printf("input url> ");
        scanf("%s", input_url);

        if (strcmp(input_url, "bye") == 0) {
            time_t end = time(NULL); // End time
            int result = (int)difftime(end, start); // Calculate time
            FILE *fp = fopen(logpath, "a"); // Open log file to append
            fprintf(fp, "[Terminated] run time: %d sec.\n", result);
            fprintf(fp, "#request hit : %d, miss : %d\n", hit_count, miss_count);
            fclose(fp); // Close file
            break;
        }

        sha1_hash(input_url, hashed_url); // Hash the input URL

        char dir[4];
        strncpy(dir, hashed_url, 3); // First 3 chars for dir
        dir[3] = '\0';
        char *file = hashed_url + 3; // Remaining for file

        char path[2048];
        sprintf(path, "%s/cache", home); // ~/cache
        mkdir(path, 0777);

        char subdir[2048];
        sprintf(subdir, "%s/%s", path, dir); // ~/cache/xxx
        mkdir(subdir, 0777);

        char filepath[2048];
        sprintf(filepath, "%s/%s", subdir, file); // Full file path

        FILE *log_fp = fopen(logpath, "a"); // Log open
        time_t now = time(NULL);
        struct tm *t = localtime(&now);
        total_requests++;

        if (access(filepath, F_OK) == 0) { // File exists
            hit_count++;
            fprintf(log_fp, "[Hit]%s/%s-[%04d/%02d/%02d, %02d:%02d:%02d]\n", dir, file, t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
            fprintf(log_fp, "[Hit]%s\n", input_url);
        } else {
            miss_count++;
            mkdir(subdir, 0777); // Make dir (redundant safety)
            FILE *fp = fopen(filepath, "w"); // Create file
            if (fp) fclose(fp);
            fprintf(log_fp, "[Miss]%s-[%04d/%02d/%02d, %02d:%02d:%02d]\n", input_url, t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
        }

        fclose(log_fp); // Close log
    }

    return 0;
}

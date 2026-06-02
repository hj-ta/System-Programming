////////////////////////////////////////////////////////////////////////////////
// Filename   : proxy_cache.c                                                 //
// Date       : 2025/04/03                                                    //
// Version    : 1.0                                                           //
// OS         : Linux Ubuntu 16.04 LTS 64bits                                 //
// Subject    : System Programming (Proxy Assignment #1-1)                    //
// Author     : Lee Ho Jung                                                   //
// Student ID : 2022202109                                                    //
// ---------------------------------------------------------------------------//
//Title :  System Programming Assignment #1-1 (proxy server)                  //
// Description :  This program implements a simple proxy server that caches   //
//                URLs using SHA-1 hashing. It creates a directory structure  //
//                based on the hashed URL and stores the file in the cache.   //
//                The program continues to accept URLs until "bye" is entered.//
//                The program uses the OpenSSL library for SHA-1 hashing.     //
//                The program also retrieves the user's home directory using  //
//                the getpwuid function.                                      //
////////////////////////////////////////////////////////////////////////////////

#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <openssl/sha.h>
#include <sys/types.h>
#include <unistd.h>
#include <pwd.h>

/////////////////////////////////////////////////////////////////////////////////
// Function: sha1_hash                                                         //
// Purpose : Hashes the given URL using SHA-1 and converts it to a hex string. //
// Inputs  : input_url - URL string to be hashed                               //
//           hashed_url - buffer to store the resulting hex string             //
// Returns : pointer to hashed_url                                             //  
/////////////////////////////////////////////////////////////////////////////////
char *sha1_hash(char *input_url, char *hashed_url) {
    unsigned char hashed_160bits[20];
    char hashed_hex[41];
    int i;

    SHA1((const unsigned char *)input_url, strlen(input_url), hashed_160bits); // Perform SHA1 hashing

    for(i = 0; i < sizeof(hashed_160bits); i++) // Convert to hexadecimal string
        sprintf(hashed_hex + i*2, "%02x", hashed_160bits[i]);

    strcpy(hashed_url, hashed_hex); // Copy the result into hashed_url
    return hashed_url;
}

///////////////////////////////////////////////////////////////////////
// Function: getHomeDir                                              //
// Purpose : Retrieves the current user's home directory path.       //
// Inputs  : home - buffer to store the path                         //
// Returns : pointer to home                                         //
///////////////////////////////////////////////////////////////////////

char *getHomeDir(char *home) {
    struct passwd *usr_info = getpwuid(getuid());
    strcpy(home, usr_info->pw_dir);
    return home;
}

///////////////////////////////////////////////////////////////////////
// Function: main                                                    //
// Purpose : Reads URL input, hashes it,                             //
//            and creates directory and file                         //
//           in ~/cache based on the hashed result.                  //
//           Program terminates when "bye" is entered.               //
///////////////////////////////////////////////////////////////////////

int main() {
    char input_url[1024];
    char hashed_url[41];
    char home[1024];

    getHomeDir(home); // retrieve user's home directory

    while (1) {
        printf("input url> ");
        scanf("%s", input_url);

        if (strcmp(input_url, "bye") == 0)
            break; // exit on "bye"

        sha1_hash(input_url, hashed_url); // Hash the input URL

        char dir[4];
        strncpy(dir, hashed_url, 3); // first 3 characters for directory name
        dir[3] = '\0';

        char *file = hashed_url + 3; // remaining characters for file name

        char path[2048]; // create ~/cache directory
        sprintf(path, "%s/cache", home);
        mkdir(path, 0777);

        char subdir[2048]; // create subdirectory using first 3 characters of hash
        sprintf(subdir, "%s/%s", path, dir);
        mkdir(subdir, 0777);

        char filepath[2048]; // build full path for the cache file
        sprintf(filepath, "%s/%s", subdir, file);

        FILE *fp = fopen(filepath, "r"); // create file only if it does not already exist
        if (!fp) {
            fp = fopen(filepath, "w");
            if (fp) fclose(fp);
        }
    }

    return 0;
}

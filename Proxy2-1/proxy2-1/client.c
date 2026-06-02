///////////////////////////////////////////////////////////////////////
// File Name : client.c                                              //
// Date      : 2025/05/01                                            //
// OS        : Ubuntu 16.04 LTS 64bits                               //
// Author    : Lee Ho Jung                                           //
// ----------------------------------------------------------------- //
// Title     : System Programming Assignment #2-1 (proxy client)     //
// Description : Connects to proxy server and sends URL requests.    //
//               Receives HIT or MISS result from server.            //
//               Interacts via standard I/O with user.               //
//                                                                   //
// Input : URL string from user via keyboard                         //
// Output: HIT or MISS message from server displayed on screen       //
///////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>

#define BUFFSIZE 1024
#define PORTNO    40000

int main() {
    struct sockaddr_in server_addr;       // Server address structure
    int socket_fd, len;                   // Socket file descriptor and read length
    char buf[BUFFSIZE];                   // Communication buffer
    char haddr[] = "127.0.0.1";           // Localhost address (loopback)

    ///////////////////////////////////////////////////////////////////////
    // socket()                                                           //
    // ================================================================== //
    // Create a TCP socket using IPv4.                                    //
    ///////////////////////////////////////////////////////////////////////
    socket_fd = socket(PF_INET, SOCK_STREAM, 0);
    if (socket_fd == -1) {
        printf("client: can't open stream socket\n");
        exit(1);
    }

    ///////////////////////////////////////////////////////////////////////
    // Prepare server address info                                        //
    ///////////////////////////////////////////////////////////////////////
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(haddr);
    server_addr.sin_port = htons(PORTNO);

    ///////////////////////////////////////////////////////////////////////
    // connect()                                                          //
    // ================================================================== //
    // Connect to the proxy server. If fails, terminate the program.     //
    ///////////////////////////////////////////////////////////////////////
    if (connect(socket_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        printf("client: can't connect to server\n");
        exit(1);
    }

    ///////////////////////////////////////////////////////////////////////
    // Print initial prompt                                               //
    ///////////////////////////////////////////////////////////////////////
    write(STDOUT_FILENO, "input url > ", 12);  // Prompt user to input URL

    ///////////////////////////////////////////////////////////////////////
    // Communication Loop                                                 //
    // ================================================================== //
    // 1. Read URL input from user via keyboard (STDIN).                  //
    // 2. Send input to server via socket.                                //
    // 3. Receive HIT or MISS response from server.                       //
    // 4. Print server response to screen (STDOUT).                       //
    // 5. If input is "bye", terminate the client.                        //
    ///////////////////////////////////////////////////////////////////////
    while ((len = read(STDIN_FILENO, buf, sizeof(buf))) > 0) {
        buf[len] = '\0';  // Null-terminate the string

        // Send input to server
        if (write(socket_fd, buf, strlen(buf)) > 0) {
            if (!strncmp(buf, "bye", 3))  // If input is "bye", exit
                break;

            // Receive HIT or MISS from server
            int r = read(socket_fd, buf, sizeof(buf));
            if (r > 0) {
                write(STDOUT_FILENO, buf, r);  // Display result to user
            }
        }

        memset(buf, 0, sizeof(buf));             // Clear buffer
        write(STDOUT_FILENO, "\ninput url > ", 13);  // Prompt next input
    }

    close(socket_fd);  // Close socket
    return 0;
}


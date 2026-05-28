//////////////////////////////////////////////////////////////////
// File Name	: proxy_cache.c					//
// Date		: 2021/04/09					//
// OS		: Ubuntu 16.04 LTS 64bits			//
// Author	: Kim Hayoung					//
// Student ID	: 2017202083					//
// -----------------------------------------------------------	//
// Title : System Programming Assignment #1-3 (proxy server)	//
// Description : This program separate main process and  	//
//		sub process. Main process fork sub process	//
//		main process scan input CMD, sub process	//
//		sub process execute Assignment #1-2.		//
//////////////////////////////////////////////////////////////////		
#include <stdio.h>
#include <string.h>
#include <openssl/sha.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>


//////////////////////////////////////////////////////////////////
// sha1_hash							//
// ============================================================ //
// Input: char* -> input url from main function			//
//								//
// Output: char* -> hashed_url is hashed data from input url  	//
//		null - fail					//
//		not null - success				//
// Purpose: Using SHA1 function, hash input_url to hashed url	// 
//////////////////////////////////////////////////////////////////
char *sha1_hash(char *input_url, char *hashed_url){
	unsigned char hashed_160bits[20];
	char hashed_hex[41];
	int i;
	
	SHA1(input_url, strlen(input_url), hashed_160bits);
	
	for(i=0;i<sizeof(hashed_160bits); i++)
		sprintf(hashed_hex + i * 2, "%02x", hashed_160bits[i]);
	strcpy(hashed_url, hashed_hex);
	return hashed_url;
}

//////////////////////////////////////////////////////////////////
// getHomDir							//
// ============================================================ //
// Input: char* -> To save home directory and send to main func	//
//								//
// Output: char* -> Save home directory to char* home and return//
//								//
// Purpose: Using function getpwuid, getuid for get home 	//
//	directory 						//
//////////////////////////////////////////////////////////////////
char *getHomeDir(char *home){
	struct passwd *usr_info = getpwuid(getuid());
	strcpy(home, usr_info->pw_dir);
	return home;
}

//////////////////////////////////////////////////////////////////
// check_Dir							//
// ============================================================ //
// Input: char* -> Check directory already existed		//
//								//
// Output: No							//
//								//
// Purpose: Check directory already existed. if not existed, 	//
//	make a directory with permission 0777			//
//////////////////////////////////////////////////////////////////
void check_dir(char* dir){	
	DIR *check_dir;

	check_dir = opendir(dir);
	if(check_dir==NULL)
		mkdir(dir, 0777); //Make cache directory
	closedir(check_dir);	
	return;
}

int main(){
	time_t main_start, main_end; //check main process time
	time(&main_start); //check main process start time
	
	FILE *fp;	
	char Homedir[100];
	char Logdir[100];
	umask(000); //Set permission
	getHomeDir(Homedir); //Get home directory 
	strcpy(Logdir, Homedir); //Copy home directory
	strcat(Homedir, "/cache"); //To set cache directory
	strcat(Logdir, "/logfile"); //To set log directory	
	check_dir(Homedir);
	check_dir(Logdir);
	strcat(Logdir, "/logfile.txt");
	fp=fopen(Logdir, "a");
	
	int num_of_sub=0; //number of sub process
	char buf[255];
	pid_t pid;
	int status;
	while(1){
		printf("[%d]input CMD> ", getpid());
		scanf("%s", buf);
		if(strcmp(buf, "quit")==0){ //when main process quit
			time(&main_end); //check main process end
			int main_time=(double)(main_end - main_start); //calculate main process time
			fprintf(fp, "**SERVER** [Terminated] run time: %d sec. #sub process: %d\n", main_time, num_of_sub);
			fclose(fp);
			break; //end
		}
		else if(strcmp(buf, "connect")==0){ //when connect
			num_of_sub++; //add count of sub process executed
			if((pid=fork())<0)
				printf("fork error\n");
			else if(pid==0){ //execute Hit of Miss
				int num_of_hit=0, num_of_miss=0;
				time_t now, begin, end;
				time(&begin);
				while(1){ //Loop
					DIR *check_dir_f;
					char input_url[100]; //input data
					char hashed_url[100]; //hashed data
					char name_of_dir[4]; //name of directory
					char dir_of_file[100]; //directory of file
					struct tm *ltp;		
					struct dirent *file = NULL;
	
					printf("[%d]input URL> ", getpid());
					scanf("%s", input_url); //scanf data
					time(&now);
					ltp=localtime(&now);
		
					if(strcmp(input_url, "bye")==0) //bye command
						break;
					sha1_hash(input_url, hashed_url); //hashed
					strncpy(name_of_dir, hashed_url, 3);
					name_of_dir[3]='\0'; //set null	
	
					strcpy(dir_of_file, Homedir);
					strcat(dir_of_file, "/");
					strcat(dir_of_file, name_of_dir);
		
					check_dir_f = opendir(dir_of_file);
					if(check_dir_f == NULL){ //MISS
						mkdir(dir_of_file, 0777); //make directory with 3 char
						strcat(dir_of_file, "/");
						strcat(dir_of_file, hashed_url+3); //except 3 char
		
						creat(dir_of_file, 0644); //make file
						fprintf(fp, "[Miss]%s-[%d/%02d/%02d, %02d:%02d:%02d]\n",input_url, 1900+ltp->tm_year, ltp->tm_mon, ltp->tm_mday, ltp->tm_hour, ltp->tm_min, ltp->tm_sec );
						num_of_miss++;
	
					}	//same directory existed
					else{
						int check_hit=0;
						while((file = readdir(check_dir_f)) !=NULL){
							if(strcmp(hashed_url+3, file->d_name)==0){
								fprintf(fp, "[Hit]%s/%s-[%d/%02d/%02d, %02d:%02d:%02d]\n", name_of_dir, hashed_url+3, 1900+ltp->tm_year, ltp->tm_mon, ltp->tm_mday, ltp->tm_hour, ltp->tm_min, ltp->tm_sec );
								fprintf(fp, "[Hit]%s\n", input_url);
								num_of_hit++;
								check_hit++;
							}
						}
						if(check_hit == 0){ //when file not existed
							creat(dir_of_file, 0644);
							fprintf(fp, "[Miss]%s-[%d/%02d/%02d, %02d:%02d:%02d]\n",input_url, 1900+ltp->tm_year, ltp->tm_mon, ltp->tm_mday, ltp->tm_hour, ltp->tm_min, ltp->tm_sec );
							num_of_miss++;
						}
					}
					closedir(check_dir_f);
				}
				time(&end); //end time
				int exe_time = (double)(end - begin); //calculate execute time
				fprintf(fp, "[Terminated] run time: %d sec. #request hit : %d, miss : %d\n", exe_time, num_of_hit, num_of_miss);
				return 0;		
			}
			if((pid=waitpid(pid, &status, 0))<0) //wait return of sub process
				printf("waitpid error\n");
		}
	}
	return 0; 
}


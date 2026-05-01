#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <pwd.h>
#include <stdlib.h>
#include <dirent.h>
#include <ctype.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <stdbool.h>

#define BLUE "\x1b[34;1m"
#define DEFAULT "\x1b[0m"


volatile sig_atomic_t interrupted = 0;

void handle_sigint(int sig) {
    interrupted = 1;
    write(STDOUT_FILENO, "\n", 1);
    
}


// Comparison function for qsort
int compare_pids(const void *a, const void *b) {
    return (*(int*)a - *(int*)b);
}

// Helper to check if a string is numeric (a PID)
int is_pid_dir(const char *name) {
    for (int i = 0; name[i] != '\0'; i++) {
        if (!isdigit(name[i])) return 0;
    }
    return 1;
}

void handle_lp() {
    DIR *dir = opendir("/proc");
    if (!dir) {
        perror("Could not open /proc");
        return;
    }

    struct dirent *entry;
    int pids[5000]; // Array to store PIDs for sorting
    int count = 0;

    // 1. Collect all numeric directory names (PIDs)
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_type == DT_DIR && is_pid_dir(entry->d_name)) {
            pids[count++] = atoi(entry->d_name);
        }
    }
    closedir(dir);

    // 2. Sort the PIDs
    qsort(pids, count, sizeof(int), compare_pids);

    // 3. Iterate through sorted PIDs and print info
    for (int i = 0; i < count; i++) {
        char path[256];
        struct stat st;
        struct passwd *pw;
        char cmdline[1024] = "";

        // Get User Info (Owner of /proc/[PID])
        snprintf(path, sizeof(path), "/proc/%d", pids[i]);
        if (stat(path, &st) == 0) {
            pw = getpwuid(st.st_uid);
        } else {
            continue; // Skip if we can't access it
        }

        // Get Command Info (/proc/[PID]/cmdline)
        snprintf(path, sizeof(path), "/proc/%d/cmdline", pids[i]);
        FILE *f = fopen(path, "r");
        if (f) {
            // Read first string from cmdline (it ends at first null byte)
            if (fgets(cmdline, sizeof(cmdline), f) == NULL) {
                cmdline[0] = '\0';
            }
            fclose(f);
        }

        // Print: PID USER COMMAND
        printf("%d %s %s\n", pids[i], (pw ? pw->pw_name : "unknown"), cmdline);
    }
}


int main()
{
    struct sigaction action = {0};
    action.sa_handler = handle_sigint;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);


    char* temp;
    char input[1024]; // raw input from command line
    char* argv[64]; //for each argument provided by command line

    
    
    while(1)
    {
        interrupted = 0;
        temp = getcwd(NULL, 0);
        if (temp != NULL)
        {
            printf("%s[%s]> %s", BLUE, temp, DEFAULT);
            fflush(stdout);
            free(temp);

            if (fgets(input, sizeof(input), stdin) == NULL) 
            {
                if (interrupted) {
                    // Clear the error state of stdin and restart the loop
                    clearerr(stdin);
                    continue;
                } else {
                    // Actual EOF received
                    break;
                }
            }
            //gets input from command line
            
            input[strcspn(input, "\n")] = 0;

            int i = 0;
            char *token = strtok(input, " ");

            while(token != NULL && i < 63)
            {
                argv[i] = token;
                i++;
                token = strtok(NULL, " ");
            }
            argv[i] = NULL;
            

            if(argv[0] != NULL)
            {
                //  handle commands:
                if (strcmp(argv[0], "cd") == 0) 
                {
                    char *targetDir = argv[1];
                    char resolvedPath[1024];

                    struct passwd *pw = getpwuid(getuid());
                    if (pw == NULL) {
                        perror("getpwuid failed");
                        return 1;
                    }
                    char *home = pw->pw_dir;

                    if (targetDir == NULL || strcmp(targetDir, "~") == 0) {
                        strcpy(resolvedPath, home);
                    } 
                    else if (targetDir[0] == '~' && targetDir[1] == '/') {
                        
                        snprintf(resolvedPath, sizeof(resolvedPath), "%s%s", home, targetDir + 1);
                    } 
                    else {
                        strncpy(resolvedPath, targetDir, sizeof(resolvedPath));
                    }

                    if (chdir(resolvedPath) != 0) {
                        perror("cd failed");
                    }

                }

                else if (strcmp(argv[0], "exit") == 0) 
                {
                    exit(EXIT_SUCCESS);
                }

                /*
                else if (strcmp(argv[0], "loop") == 0) 
                {
                    int i = 0;
                    while(1)
                    {
                        i += 1;
                        printf("%d", i);
                    }
                } */

                else if(strcmp(argv[0], "pwd") == 0)
                {
                    temp = getcwd(NULL, 0);
                    printf("%s[%s]> %s", DEFAULT, temp, BLUE);
                    free(temp);
                    printf("\n");
                }

                else if(strcmp(argv[0], "lf") == 0)
                {
                    DIR* dp = opendir(getcwd(NULL, 0));
                    struct dirent* dirp;

                    if(dp == NULL)
                    {
                        fprintf(stderr, "Cannot open %s\n, ", temp);
                        exit(EXIT_FAILURE);
                    }
                    while ((dirp = readdir(dp)) != NULL) printf("%s\n", dirp->d_name);
                    closedir(dp);
                }

                else if(strcmp(argv[0], "lp") == 0)
                {
                    handle_lp();
                }

                else
                {
                    pid_t pid = fork();
                    if(pid < 0)
                    {
                        perror("fork");
                    }
                    else if(pid == 0) 
                    {
                        // In the child process:
                        if (execvp(argv[0], argv) == -1) {
                            perror("Execution failed");
                            exit(EXIT_FAILURE);
                        }
                    }
                    else
                    {
                        // In the parent process:
                        int status;
                        waitpid(pid, &status, 0);
                    }
                }
            }
            
        }
    }
}

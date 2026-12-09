#include "exec.h"

#include <stdlib.h> // for malloc, realloc, and free
#include <unistd.h> // for fork
#include <string.h> // for strlen


void exec_init(char *environment) {
    if (environment == NULL) {
        env = NULL;
        return;
    }

    // resize env and copy environment into env
    long env_length = strlen(environment);
    env = (char *) malloc((env_length+1) * sizeof(char));
    if (env == NULL) {
        return;
    }
    for (size_t i = 0; i < env_length; ++i) {
        env[i] = environment[i];
    }

    env[env_length] = '\0';
    return;

}

void exec_cleanup() {
    if (env == NULL) {
        return;
    }

    // clean up env
    free(env);
    env = NULL;
    return;

}


pid_t execute_process(const char *command, char **argv) {
    if (command == NULL || argv == NULL) {
        return (pid_t) -1;
    }

    pid_t pVal = fork();

    if (pVal < 0) { // an error has occurred 
        return pVal;
    }

    if (pVal == 0) {
        // child calls execve to execute the process
        char* envp[2];
        envp[0] = env;
        envp[1] = NULL;
        execve(command, argv, envp);

        // if there is a failure
        _exit(EXIT_FAILURE);
    }

    // parent returns child process ID
    return pVal;
}


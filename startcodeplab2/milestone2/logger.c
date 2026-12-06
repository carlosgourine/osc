#include "logger.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <signal.h>

static int pipe_file_descriptor[2];
static pid_t logger_process_id = -1;

int write_to_log_process(char *msg){
    if(msg == NULL || logger_process_id <= 0){return -1;}

    size_t message_length = strlen(msg) + 1;
    size_t total_written = 0;

    while(total_written < message_length){
        ssize_t bytes_written = write(pipe_file_descriptor[1], msg + total_written, message_length - total_written);

        if(bytes_written < 0){
            if(errno == EINTR){continue;}
            perror("write failed");
            return -1;
        }
        if(bytes_written == 0){return -1;}

        total_written += (size_t)bytes_written;
    }

    return 0;
}
int create_log_process(){
    if(signal(SIGPIPE, SIG_IGN) == SIG_ERR){
    perror("signal failed");
    return -1;
}
    if(pipe(pipe_file_descriptor) == -1){
        perror("pipe failed");
        return -1;
    }

    logger_process_id = fork();

    if(logger_process_id == 0){
        close(pipe_file_descriptor[1]);
        char character;
        int fd = pipe_file_descriptor[0];
        int sequence_number = 0;
        int new_message = 1;
        FILE *log_file = fopen("gateway.log", "a");
        if(log_file == NULL){
         perror("Error opening log file");
         close(fd);
         _exit(1);
}

        while(1){
            ssize_t bytes_read = read(fd, &character, 1);

            if(bytes_read == 0){break;}
            else if(bytes_read < 0){
            perror("read failed");
    close(fd);
    fclose(log_file);
    _exit(1);
}


if(new_message == 1){
    time_t now = time(NULL);
    struct tm *time_info = localtime(&now);
    char timestamp[64];

    if(time_info == NULL || strftime(timestamp, sizeof(timestamp), "%a %b %d %H:%M:%S %Y", time_info) == 0){
        fprintf(stderr, "Timestamp failed\n");
        fclose(log_file);
        close(fd);
        _exit(1);
    }

    if(fprintf(log_file, "%d - %s - ", sequence_number, timestamp) < 0){
        perror("Log prefix failed");
        fclose(log_file);
        close(fd);
        _exit(1);
    }
    new_message = 0;
}

if(character == '\0'){
    if(fputc('\n', log_file) == EOF || fflush(log_file) == EOF){
        perror("Log write failed");
        fclose(log_file);
        close(fd);
        _exit(1);
    }
    sequence_number++;
    new_message = 1;
}
else{
    if(fputc(character, log_file) == EOF){
        perror("Log write failed");
        fclose(log_file);
        close(fd);
        _exit(1);
    }
}

        }

        close(fd);
if(fclose(log_file) == EOF){
    perror("Log file close failed");
    _exit(1);
}
_exit(0);
    }
    else if(logger_process_id > 0){
        close(pipe_file_descriptor[0]);
        return 0;
    }
    else{
        perror("fork failed");
        close(pipe_file_descriptor[0]);
        close(pipe_file_descriptor[1]);
        return -1;
    }
    
}

int end_log_process(){
    if(logger_process_id <= 0){return -1;}

    int close_result = close(pipe_file_descriptor[1]);
    if(close_result == -1){perror("close failed");}

    int status;
    pid_t result = waitpid(logger_process_id, &status, 0);
    logger_process_id = -1;

    if(result == -1){
        perror("waitpid failed");
        return -1;
    }

    if(close_result == -1){return -1;}

    if(!WIFEXITED(status) || WEXITSTATUS(status) != 0){
        fprintf(stderr, "Logger process failed\n");
        return -1;
    }

    return 0;
}
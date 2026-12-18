#include "config.h"
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <limits.h>
#include "connmgr.h"
#include "datamgr.h"
#include "sensor_db.h"
/*
 * AI disclosure:
 *
 * This project is based on my implementations from the previous
 * project labs and the provided starter code.
 *
 * I used ChatGPT (OpenAI, December 2026) for assistance with:
 * - Adapting sbuffer.c so both the data manager and storage manager
 *   read each measurement, using flags and condition variables.
 * - Adapting datamgr.c and sensor_db.c to work with the shared buffer.
 * - Implementing the connection timeout and managing client threads
 *   in connmgr.c.
 * - Making the pipe-based logging system thread-safe using a mutex.
 * - Integrating the different modules in main.c, including thread
 *   creation, termination and resource cleanup.
 * - Generating and adapting code for these changes, debugging,
 *   writing additional Python tests and interpreting Valgrind
 *   and Helgrind results.
 *
 * Source: OpenAI ChatGPT, https://chatgpt.com/
 */

static int pipe_file_descriptor[2];
static pid_t logger_process_id = -1;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

static int write_message(char *msg){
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
int write_to_log_process(char *msg){
    pthread_mutex_lock(&log_mutex);
    int result = write_message(msg);
    pthread_mutex_unlock(&log_mutex);
    return result;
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
        FILE *log_file = fopen("gateway.log", "w");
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

                if(fprintf(log_file, "%d %s ", sequence_number, timestamp) < 0){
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
int main(int argc, char *argv[]){
    if(argc != 3){
        fprintf(stderr,"Usage: ./sensor_gateway <port> <max_clients>\n");
        return 1;
    }

    char *end;
    long port = strtol(argv[1],&end,10);
    if(*end != '\0' || port < 1024 || port > 65535){return 1;}

    errno = 0;
    long max_conn = strtol(argv[2],&end,10);
    if(errno != 0 || *end != '\0' || max_conn <= 0 || max_conn > INT_MAX){
        return 1;
    }

    FILE *map = fopen("room_sensor.map","r");
    if(map == NULL){
        perror("room_sensor.map");
        return 1;
    }

    datamgr_load_map(map);
    fclose(map);

    sbuffer_t *buffer = NULL;

    if(sbuffer_init(&buffer)!=SBUFFER_SUCCESS){
        datamgr_free();
        return 1;
    }

    if(create_log_process()!=0){
        sbuffer_free(&buffer);
        datamgr_free();
        return 1;
    }

    FILE *file = open_db("data.csv",false);

    if(file == NULL){
        end_log_process();
        sbuffer_free(&buffer);
        datamgr_free();
        return 1;
    }

    connmgr_args_t manager = {(int)port,(int)max_conn,buffer,0};
    storage_args_t storage = {buffer,file,0};

    pthread_t data_thread;
    pthread_t storage_thread;
    pthread_t conn_thread;

    sensor_data_t einde = {0};
    int failed = 0;

    if(pthread_create(&data_thread,NULL,datamgr_run,buffer)!=0){
        failed = 1;
        close_db(file);
    }
    else{
        if(pthread_create(&storage_thread,NULL,storagemgr_run,&storage)!=0){
            failed = 1;
            close_db(file);
            sbuffer_insert(buffer,&einde);
        }
        else{
            if(pthread_create(&conn_thread,NULL,connmgr_run,&manager)!=0){
                failed = 1;
                sbuffer_insert(buffer,&einde);
            }
            else{
                if(pthread_join(conn_thread,NULL)!=0){
                    exit(EXIT_FAILURE);
                }
            }

            if(pthread_join(storage_thread,NULL)!=0){
                exit(EXIT_FAILURE);
            }
        }

        if(pthread_join(data_thread,NULL)!=0){
            exit(EXIT_FAILURE);
        }
    }

    if(manager.failed || storage.failed){
        failed = 1;
    }

    datamgr_free();
    sbuffer_free(&buffer);

    if(end_log_process()!=0){
        failed = 1;
    }

    return failed;
}
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <ctype.h>

int main(void)
{   
    int pipe_file_descriptor[2];

if (pipe(pipe_file_descriptor) == -1)
{
    perror("pipe failed");
    return 1;
}
    pid_t process_id = fork();

    if (process_id == 0)
    {   
        close(pipe_file_descriptor[1]);
        char buffer[100] = {0};
        size_t count = sizeof(buffer) - 1;
        int fd = pipe_file_descriptor[0];

        ssize_t bytes_read = read(fd, buffer, count);

        if(bytes_read>0){ 
            
            for (int i = 0; buffer[i] != '\0'; i++){ 
        
            if (islower((unsigned char)buffer[i]))
         {
            buffer[i] = toupper((unsigned char)buffer[i]);
         }
            else if (isupper((unsigned char)buffer[i]))
         {
            buffer[i] = tolower((unsigned char)buffer[i]);
          }
            }
            printf("Child received: %s\n", buffer);}
        else if(bytes_read==0){ printf("Parent closed the pipe\n");}
        else if(bytes_read<0){perror("read failed");}
                close(fd);

    }
    else if (process_id > 0)
    {   close(pipe_file_descriptor[0]);
        char message[] = "Hi There";
        write(pipe_file_descriptor[1], message, sizeof(message));
        close(pipe_file_descriptor[1]);
        waitpid(process_id, NULL, 0);
    }
    else
    {
        perror("fork failed");
        return 1;
    }

    return 0;
}
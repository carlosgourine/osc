/**
 * \author Carlos Gourine
 */

#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "config.h"
#include "lib/tcpsock.h"
#include <pthread.h>
#include "connmgr.h"
#include <sys/socket.h>
#include <sys/time.h>

typedef struct{
    tcpsock_t *client;
    sbuffer_t *buffer;
    pthread_t thread;
    int failed;
} client_args_t;

int receive_data(tcpsock_t *client, void *buffer, int size){
    int total_received = 0;
    while(total_received < size){
        int bytes = size-total_received;
        int result = tcp_receive(client,(char *)buffer+total_received,&bytes);
        if(result != TCP_NO_ERROR){return result;}
        if(bytes <= 0){return TCP_CONNECTION_CLOSED;}
        total_received += bytes;
    }
    return TCP_NO_ERROR;
}
void *handle_client(void *arg){
    client_args_t *info = (client_args_t *)arg;
    tcpsock_t *client = info->client;
    sensor_data_t data;
    sensor_id_t id = 0;
    char msg[100];
    int result;
    int sd;
    struct timeval timeout = {TIMEOUT,0};

    if(tcp_get_sd(client,&sd)!=TCP_NO_ERROR ||
       setsockopt(sd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))<0){
        info->failed = 1;
        tcp_close(&client);
        return NULL;
    }

    do{
        result = receive_data(client,&data.id,sizeof(data.id));
        if(result != TCP_NO_ERROR){break;}

        result = receive_data(client,&data.value,sizeof(data.value));
        if(result != TCP_NO_ERROR){break;}

        result = receive_data(client,&data.ts,sizeof(data.ts));
        if(result != TCP_NO_ERROR){break;}

        if(data.id == 0){
            if(write_to_log_process("Received sensor data with invalid sensor node ID 0")<0){
                info->failed = 1;
            }
            continue;
        }

        if(id == 0){
            id = data.id;
            snprintf(msg,sizeof(msg),"Sensor node %u has opened a new connection",(unsigned int)id);
            if(write_to_log_process(msg)<0){info->failed = 1;}
        }

        if(sbuffer_insert(info->buffer,&data)!=SBUFFER_SUCCESS){
            info->failed = 1;
            break;
        }

    }while(result == TCP_NO_ERROR);

    tcp_close(&client);

    if(id != 0){
        snprintf(msg,sizeof(msg),"Sensor node %u has closed the connection",(unsigned int)id);
        if(write_to_log_process(msg)<0){info->failed = 1;}
    }

    return NULL;
}

void *connmgr_run(void *arg){
    connmgr_args_t *manager = (connmgr_args_t *)arg;
    tcpsock_t *server = NULL;
    int conn_counter = 0;
    sensor_data_t einde = {0};

    client_args_t *clients = calloc(manager->max_conn,sizeof(client_args_t));

    if(clients == NULL || tcp_passive_open(&server,manager->port)!=TCP_NO_ERROR){
        manager->failed = 1;
        free(clients);
        sbuffer_insert(manager->buffer,&einde);
        return NULL;
    }

    while(conn_counter < manager->max_conn){
        client_args_t *info = &clients[conn_counter];
        info->buffer = manager->buffer;

        if(tcp_wait_for_connection(server,&info->client)!=TCP_NO_ERROR){
            manager->failed = 1;
            break;
        }

        if(pthread_create(&info->thread,NULL,handle_client,info)!=0){
            tcp_close(&info->client);
            manager->failed = 1;
            break;
        }

        conn_counter++;
    }

    tcp_close(&server);

    for(int i=0;i<conn_counter;i++){
        if(pthread_join(clients[i].thread,NULL)!=0){
            fprintf(stderr,"Thread join failed\n");
            exit(EXIT_FAILURE);
        }

        if(clients[i].failed == 1){
            manager->failed = 1;
        }
    }

    free(clients);
    sbuffer_insert(manager->buffer,&einde);

    return NULL;
}





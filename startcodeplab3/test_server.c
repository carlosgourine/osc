/**
 * \author {AUTHOR}
 */

#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include "config.h"
#include "lib/tcpsock.h"
#include <pthread.h>
/**
 * Implements a sequential test server (only one connection at the same time)
 */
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
    tcpsock_t *client = (tcpsock_t *)arg;
    sensor_data_t data;
    int result;
    do{
    result = receive_data(client,&data.id,sizeof(data.id));
    if(result != TCP_NO_ERROR){break;}

    result = receive_data(client,&data.value,sizeof(data.value));
    if(result != TCP_NO_ERROR){break;}

    result = receive_data(client,&data.ts,sizeof(data.ts));
    if(result != TCP_NO_ERROR){break;}

    printf("sensor id = %" PRIu16 " - temperature = %g - timestamp = %ld\n",
           data.id,data.value,(long int)data.ts);

}while(result == TCP_NO_ERROR);
        if (result == TCP_CONNECTION_CLOSED)
            printf("Peer has closed connection\n");
        else
            printf("Error occured on connection to peer\n");
        tcp_close(&client);
        return NULL;
}

int main(int argc, char *argv[]) {
    tcpsock_t *server, *client;
    int conn_counter = 0;
    if(argc < 3) {
    	printf("Please provide the right arguments: first the port, then the max nb of clients");
    	return -1;
    }
    
    int MAX_CONN = atoi(argv[2]);
    int PORT = atoi(argv[1]);

    if(MAX_CONN <= 0){return -1;}
    pthread_t threads[MAX_CONN];

    printf("Test server is started\n");
    if (tcp_passive_open(&server, PORT) != TCP_NO_ERROR) exit(EXIT_FAILURE);
    do {
        if (tcp_wait_for_connection(server, &client) != TCP_NO_ERROR) exit(EXIT_FAILURE);
        printf("Incoming client connection\n");
        if(pthread_create(&threads[conn_counter], NULL, handle_client, client)!=0){
    fprintf(stderr,"Thread creation failed\n");
    tcp_close(&client);
    continue;
}
    conn_counter++;
    } while (conn_counter < MAX_CONN);
    for(int i=0;i<conn_counter;i++){
    if(pthread_join(threads[i],NULL)!=0){
        fprintf(stderr,"Thread join failed\n");
        exit(EXIT_FAILURE);
    }
}
    if (tcp_close(&server) != TCP_NO_ERROR) exit(EXIT_FAILURE);
    printf("Test server is shutting down\n");
    return 0;
}





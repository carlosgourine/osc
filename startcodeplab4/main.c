#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include "sbuffer.h"

static FILE *uitvoer;
static pthread_mutex_t file_mutex;

void *writer(void *arg){
    sbuffer_t *buffer = (sbuffer_t *)arg;
    sensor_data_t data;
    FILE *bestand = fopen("sensor_data","rb");
    if(bestand == NULL){
        perror("Error opening sensor_data");
        sensor_data_t einde = {0};
        sbuffer_insert(buffer,&einde);
        return NULL;
}
    while(fread(&data.id,sizeof(data.id),1,bestand)==1){
    if(fread(&data.value,sizeof(data.value),1,bestand)!=1){
        fprintf(stderr,"Error reading temperature\n");
        break;
    }

    if(fread(&data.ts,sizeof(data.ts),1,bestand)!=1){
        fprintf(stderr,"Error reading timestamp\n");
        break;
    }
    if(sbuffer_insert(buffer,&data)!=SBUFFER_SUCCESS){
    fprintf(stderr,"Error inserting sensor data\n");
    break;
}
usleep(10000);
}
fclose(bestand);
sensor_data_t einde = {0};
if(sbuffer_insert(buffer,&einde)!=SBUFFER_SUCCESS){
    fprintf(stderr,"Error inserting end marker\n");
}
    return NULL;
}

void *reader(void *arg){
    sbuffer_t *buffer = (sbuffer_t *)arg;
    sensor_data_t data;
    while(sbuffer_remove(buffer,&data)==SBUFFER_SUCCESS){
        pthread_mutex_lock(&file_mutex);
        fprintf(uitvoer,"%u, %f, %lld\n",(unsigned int)data.id,data.value,(long long)data.ts);
        pthread_mutex_unlock(&file_mutex);
        usleep(25000);
    }
    return NULL;

}

int main(){
    sbuffer_t *buffer = NULL;
    pthread_t schrijver;
    pthread_t lezer1;
    pthread_t lezer2;

if(sbuffer_init(&buffer)!=SBUFFER_SUCCESS){
    return 1;
}
uitvoer = fopen("sensor_data_out.csv","w");
if(uitvoer == NULL){
    perror("Error opening output file");
    sbuffer_free(&buffer);
    return 1;
}
if(pthread_mutex_init(&file_mutex,NULL)!=0){
    fprintf(stderr,"Mutex initialization failed\n");
    fclose(uitvoer);
    sbuffer_free(&buffer);
    return 1;
}
if(pthread_create(&schrijver,NULL,writer,buffer)!=0){
    fprintf(stderr,"Thread creation failed\n");
    fclose(uitvoer);
    pthread_mutex_destroy(&file_mutex);
    sbuffer_free(&buffer);
    return 1;
}
if(pthread_create(&lezer1,NULL,reader,buffer)!=0){
    fprintf(stderr,"Reader 1 creation failed\n");
    pthread_join(schrijver,NULL);
    fclose(uitvoer);
    pthread_mutex_destroy(&file_mutex);
    sbuffer_free(&buffer);
    return 1;
}
if(pthread_create(&lezer2,NULL,reader,buffer)!=0){
    fprintf(stderr,"Reader 2 creation failed\n");
        pthread_join(schrijver,NULL);
    pthread_join(lezer1,NULL);
    fclose(uitvoer);
    pthread_mutex_destroy(&file_mutex);
    sbuffer_free(&buffer);
    return 1;
}
if(pthread_join(schrijver,NULL)!=0){
    fprintf(stderr,"Thread join failed\n");
    return 1;
}
if(pthread_join(lezer1,NULL)!=0){
    fprintf(stderr,"Reader 1 join failed\n");
    return 1;
}
if(pthread_join(lezer2,NULL)!=0){
    fprintf(stderr,"Reader 2 join failed\n");
    return 1;
}
fclose(uitvoer);
pthread_mutex_destroy(&file_mutex);
sbuffer_free(&buffer);
    return 0;
}

#include "sensor_db.h"

FILE *open_db(char *filename, bool append){
    FILE *file_pointer;

    if(append == true){file_pointer = fopen(filename, "a");}
    else{file_pointer = fopen(filename, "w");}

    if(file_pointer == NULL){
        perror("Error opening database");
        write_to_log_process("Error opening data file.");
        return NULL;
    }

    if(write_to_log_process("A new data.csv file has been created.") < 0){
        fclose(file_pointer);
        return NULL;
    }
    return file_pointer;
}

int insert_sensor(FILE *f, sensor_id_t id, sensor_value_t value, sensor_ts_t ts){
    if(f == NULL){return -1;}

    int result = fprintf(f, "%u, %f, %lld\n", (unsigned int)id, value, (long long)ts);

    if(result < 0 || fflush(f) == EOF){
        write_to_log_process("Error inserting data.");
        return -1;
    }

    char msg[100];
    snprintf(msg,sizeof(msg),"Data insertion from sensor %u succeeded.",(unsigned int)id);

    return write_to_log_process(msg);
}


int close_db(FILE *f){
    if(f == NULL){return -1;}

    if(fclose(f) == EOF){
        write_to_log_process("Error closing data file.");
        return -1;
    }

    return write_to_log_process("The data.csv file has been closed.");
}

void *storagemgr_run(void *arg){
    storage_args_t *storage = (storage_args_t *)arg;
    sensor_data_t data;
    int result;

    while((result=sbuffer_remove(storage->buffer,&data,STORAGE_MGR))==SBUFFER_SUCCESS){
        if(insert_sensor(storage->file,data.id,data.value,data.ts)<0){
            storage->failed = 1;
        }
    }

    if(result == SBUFFER_FAILURE){storage->failed = 1;}
    if(close_db(storage->file)<0){storage->failed = 1;}

    return NULL;
}
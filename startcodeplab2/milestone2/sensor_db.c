#include "sensor_db.h"
#include "logger.h"

FILE *open_db(char *filename, bool append){
    if(create_log_process() == -1){return NULL;}

    FILE *file_pointer;

    if(append == true){file_pointer = fopen(filename, "a");}
    else{file_pointer = fopen(filename, "w");}

    if(file_pointer == NULL){
        perror("Error opening database");
        write_to_log_process("Error opening data file.");
        end_log_process();
        return NULL;
    }

    if(write_to_log_process("Data file opened.") < 0){
    fclose(file_pointer);
    end_log_process();
    return NULL;
}
return file_pointer;
}

int insert_sensor(FILE *f, sensor_id_t id, sensor_value_t value, sensor_ts_t ts){
    if(f == NULL){
        write_to_log_process("Error inserting data.");
        return -1;
    }

    int result = fprintf(f, "%u, %f, %lld\n", (unsigned int)id, value, (long long)ts);

    if(result < 0){
        write_to_log_process("Error inserting data.");
        return -1;
    }
    else{
    if(write_to_log_process("Data inserted.") < 0){return -1;}
    return 0;
}
}


int close_db(FILE *f){
    if(f == NULL){return -1;}

    int result = fclose(f);
    int log_result;

    if(result < 0){
        log_result = write_to_log_process("Error closing data file.");
    }
    else{
        log_result = write_to_log_process("Data file closed.");
    }

    int logger_result = end_log_process();

    if(result < 0 || log_result < 0 || logger_result < 0){return -1;}
    return 0;
}
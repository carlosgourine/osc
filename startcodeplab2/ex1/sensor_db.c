#include "sensor_db.h"

FILE * open_db(char * filename, bool append){
FILE *file_pointer;

if(append==true){file_pointer = fopen(filename,"a");}

else{
    file_pointer = fopen(filename,"w");
}
if (file_pointer == NULL)
{
    perror("Error opening database");
}
return file_pointer;
}
int insert_sensor(FILE * f, sensor_id_t id, sensor_value_t value, sensor_ts_t ts){
if (f == NULL)
{
    return -1;
}
int result=fprintf(f, "%u, %f, %lld\n",
        (unsigned int)id, value, (long long)ts);
if(result<0){return -1;}
else{
    return 0;
}
}


int close_db(FILE * f){
if (f == NULL)
{
    return -1;
}
int result=fclose(f);
if(result<0){return -1;}
else{return 0;}
}
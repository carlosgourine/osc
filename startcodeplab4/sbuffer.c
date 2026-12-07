/**
 * \author {AUTHOR}
 */

#include <stdlib.h>
#include <stdio.h>
#include "sbuffer.h"
#include <pthread.h>

/**
 * basic node for the buffer, these nodes are linked together to create the buffer
 */
typedef struct sbuffer_node {
    struct sbuffer_node *next;  /**< a pointer to the next node*/
    sensor_data_t data;         /**< a structure containing the data */
} sbuffer_node_t;

/**
 * a structure to keep track of the buffer
 */
struct sbuffer {
    sbuffer_node_t *head;       /**< a pointer to the first node in the buffer */
    sbuffer_node_t *tail;       /**< a pointer to the last node in the buffer */
    pthread_mutex_t mutex;
    pthread_cond_t available;
    int finished;
};

int sbuffer_init(sbuffer_t **buffer) {
    *buffer = malloc(sizeof(sbuffer_t));
    if (*buffer == NULL) return SBUFFER_FAILURE;
    (*buffer)->head = NULL;
    (*buffer)->tail = NULL;
    (*buffer)->finished = 0;
if(pthread_mutex_init(&(*buffer)->mutex,NULL)!=0){
    free(*buffer);
    *buffer = NULL;
    return SBUFFER_FAILURE;
}
if(pthread_cond_init(&(*buffer)->available,NULL)!=0){
    pthread_mutex_destroy(&(*buffer)->mutex);
    free(*buffer);
    *buffer = NULL;
    return SBUFFER_FAILURE;
}
    return SBUFFER_SUCCESS;
}

int sbuffer_free(sbuffer_t **buffer) {
    sbuffer_node_t *dummy;
    if ((buffer == NULL) || (*buffer == NULL)) {
        return SBUFFER_FAILURE;
    }
    while ((*buffer)->head) {
        dummy = (*buffer)->head;
        (*buffer)->head = (*buffer)->head->next;
        free(dummy);
    }
    pthread_mutex_destroy(&(*buffer)->mutex);
    pthread_cond_destroy(&(*buffer)->available);
    free(*buffer);
    *buffer = NULL;
    return SBUFFER_SUCCESS;
}

int sbuffer_remove(sbuffer_t *buffer, sensor_data_t *data) {
    sbuffer_node_t *dummy;
    if (buffer == NULL) return SBUFFER_FAILURE;
    pthread_mutex_lock(&buffer->mutex);

    while(buffer->head == NULL && buffer->finished == 0){
        pthread_cond_wait(&buffer->available,&buffer->mutex);
}
if(buffer->head == NULL){
    pthread_mutex_unlock(&buffer->mutex);
    return SBUFFER_NO_DATA;
}
    *data = buffer->head->data;
    dummy = buffer->head;
    if (buffer->head == buffer->tail) // buffer has only one node
    {
        buffer->head = buffer->tail = NULL;
    } else  // buffer has many nodes empty
    {
        buffer->head = buffer->head->next;
    }
    free(dummy);
    if(data->id == 0){
    buffer->finished = 1;
    pthread_cond_broadcast(&buffer->available);
    pthread_mutex_unlock(&buffer->mutex);
    return SBUFFER_NO_DATA;
}
    pthread_mutex_unlock(&buffer->mutex);
    return SBUFFER_SUCCESS;
}

int sbuffer_insert(sbuffer_t *buffer, sensor_data_t *data) {
    sbuffer_node_t *dummy;
    if (buffer == NULL) return SBUFFER_FAILURE;
dummy = malloc(sizeof(sbuffer_node_t));
if(dummy == NULL){
    if(data->id == 0){
        pthread_mutex_lock(&buffer->mutex);
        buffer->finished = 1;
        pthread_cond_broadcast(&buffer->available);
        pthread_mutex_unlock(&buffer->mutex);
        return SBUFFER_SUCCESS;
    }
    return SBUFFER_FAILURE;
}
    dummy->data = *data;
    dummy->next = NULL;
    pthread_mutex_lock(&buffer->mutex);
    if (buffer->tail == NULL) // buffer empty (buffer->head should also be NULL
    {
        buffer->head = buffer->tail = dummy;
    } else // buffer not empty
    {
        buffer->tail->next = dummy;
        buffer->tail = buffer->tail->next;
    }
    pthread_cond_signal(&buffer->available);
    pthread_mutex_unlock(&buffer->mutex);
    return SBUFFER_SUCCESS;
}

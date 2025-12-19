#ifndef CLIENT_HANDLER_H
#define CLIENT_HANDLER_H

#include "common.h"

/* Масив клієнтів */
extern client_t *clients[MAX_CLIENTS];
extern pthread_mutex_t clients_mutex;

/* Функції управління клієнтами */
void add_client(client_t *cl);
void remove_client(int uid);

/* Функції обміну повідомленнями */
void broadcast_message(char *message, int sender_uid);
void send_private_message(char *message, int sender_uid, const char *receiver_username);
void send_active_clients(int sockfd);

/* Основна функція обробки клієнта */
void *handle_client(void *arg);

#endif

#ifndef COMMON_H
#define COMMON_H

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdbool.h>

#define NAME_LEN     32
#define PSSWD_LEN    65
#define MAX_CLIENTS  100
#define EMAIL_LEN    100
#define BUFFER_SIZE  2048
#define PORT         8888
#define SERVER_IP    "127.0.0.1"

/* Структура клієнта */
typedef struct {
  struct sockaddr_in  address;             /* Інформація про IP та порт клієнта*/
  int                 sockfd;              /* Сокет */
  int                 uid;                 /* id сессії */
  int                 user_id;             /* user_id з бази даних*/
  char                username[NAME_LEN];  /* Юзернейм */
  bool                is_online;           /* Онлайн чи ні */
} client_t;

extern client_t *clients[MAX_CLIENTS];
extern pthread_mutex_t clients_mutex;

#endif

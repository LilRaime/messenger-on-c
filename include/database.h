#ifndef DATABASE_H
#define DATABASE_H

#include <postgresql/libpq-fe.h>
#include <stdbool.h>
#include "common.h"

/* Глобальне з'єднання з БД */
extern PGconn *db_conn;

/* Функції для роботи з БД */
PGconn *db_connect(const char *conninfo);
void db_disconnect();

/* Функції для користувачів */
int authenticate_user(const char *username, const char *password, int *user_id);
int register_user(const char *username, const char *password, const char *email);
void logout_user(int user_id);

/* Функції повідомлень */
int save_message(int sender_id, int receiver_id, const char *message, bool is_group);
void get_message_history(int user_id, char *buffer, int limit);
void create_read_status_private(int message_id, int receiver_id);
void create_read_status_group(int message_id, int user_id, int is_read);
void mark_message_read(int message_id, int user_id);

/* Функції пошуку */
void search_users(int sockfd, const char *keyword);
void get_user_info(int user_id, char *buffer);
int get_user_id(const char *username);

#endif

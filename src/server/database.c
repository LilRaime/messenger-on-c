#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "../../include/database.h"
#include "../../include/common.h"
#include "../../include/utils.h"

PGconn *db_conn = NULL;

/* Підключення до БД */
PGconn *db_connect(const char *conninfo) {
  PGconn *conn = PQconnectdb(conninfo);

  if (PQstatus(conn) != CONNECTION_OK) {
    fprintf(stderr, "Помилка підключення до БД: %s", PQerrorMessage(conn));
    PQfinish(conn);
    return NULL;
  }

  printf("Підключено до PostgreSQL\n");
  return conn;
}

/* Відключення від БД */
void db_disconnect() {
  if (db_conn) {
    PQfinish(db_conn);
    db_conn = NULL;
  }
}

/* Оновлення статусу онлайн */
void update_user_status(int user_id) {
  char user_id_str[32];
  snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);
  const char *updateParams[1] = {user_id_str};

  PGresult *update_res = PQexecParams(db_conn,
                                      "UPDATE users SET last_login = CURRENT_TIMESTAMP, is_online = TRUE WHERE id = $1",
                                      1, NULL, updateParams, NULL, NULL, 0);

  if (PQresultStatus(update_res) != PGRES_COMMAND_OK) {
    fprintf(stderr, "Помилка оновлення статусу: %s\n", PQerrorMessage(db_conn));
    PQclear(update_res);
    PQexec(db_conn, "ROLLBACK");
  }
  PQclear(update_res);

}

/* Реєстрація користувача */
int register_user(const char *username, const char *password, const char *email) {

  if (strlen(username) == 0 || strlen(password) == 0 || strlen(email) == 0)
    return 0;

  char password_hash[PSSWD_LEN];
  sha256_hash(password, password_hash);

  const char *paramValues[3] = {username, password_hash, email};

  PGresult *begin_res = PQexec(db_conn, "BEGIN");
  if (PQresultStatus(begin_res) != PGRES_COMMAND_OK) {
    fprintf(stderr, "Помилка початку транзакції: %s\n", PQerrorMessage(db_conn));
    PQclear(begin_res);
    return 0;
  }
  PQclear(begin_res);

  PGresult *res = PQexecParams(db_conn,
                               "INSERT INTO users (username, password, email) "
                               "VALUES ($1, $2, $3) RETURNING id",
                               3, NULL, paramValues, NULL, NULL, 0);

  if (PQresultStatus(res) != PGRES_TUPLES_OK) {
    fprintf(stderr, "Помилка реєстрації: %s\n", PQerrorMessage(db_conn));
    PQclear(res);
    PQexec(db_conn, "ROLLBACK");
    return 0;
  }

  int user_id = atoi(PQgetvalue(res, 0, 0));
  PQclear(res);
  update_user_status(user_id);

  PGresult *commit_res = PQexec(db_conn, "COMMIT");
  PQclear(commit_res);

  return user_id;
}

/* Авторизація користувача */
int authenticate_user(const char *username, const char *password, int *user_id) {

  char password_hash[PSSWD_LEN];
  sha256_hash(password, password_hash);

  const char *paramValues[2] = {username, password_hash};
  PGresult *res = PQexecParams(db_conn,
                               "SELECT id FROM users WHERE username = $1 AND password = $2",
                               2, NULL, paramValues, NULL, NULL, 0);

  if (PQresultStatus(res) != PGRES_TUPLES_OK) {
    fprintf(stderr, "Помилка запиту: %s\n", PQerrorMessage(db_conn));
    PQclear(res);
    return 0;
  }

  if (PQntuples(res) == 0) {
    PQclear(res);
    return 0;
  }

  *user_id = atoi(PQgetvalue(res, 0, 0));
  PQclear(res);
  update_user_status(*user_id);

  return 1;
}

/* Вихід користувача */
void logout_user(int user_id) {
    char user_id_str[32];
    snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);
    const char *paramValues[1] = {user_id_str};

    PGresult *res = PQexecParams(db_conn,
                                 "UPDATE users SET is_online = FALSE WHERE id = $1",
                                 1, NULL, paramValues, NULL, NULL, 0);
    PQclear(res);
}

/* Пошук користувачів */
void search_users(int sockfd, const char *keyword) {
  if (!keyword || strlen(keyword) == 0) {
    send(sockfd, "Помилка: порожній запит\n", 41, 0);
    return;
  }

  char search_pattern[256];
  snprintf(search_pattern, sizeof(search_pattern), "%%%s%%", keyword);

  const char *paramValues[1] = {search_pattern};

  PGresult *res = PQexecParams(db_conn,
                               "SELECT username, email FROM users "
                               "WHERE is_online = TRUE AND username ILIKE $1 "
                               "LIMIT 20",
                               1, NULL, paramValues, NULL, NULL, 0);

  if (PQresultStatus(res) != PGRES_TUPLES_OK) {
    send(sockfd, "Помилка пошуку\n", 25, 0);
    PQclear(res);
    return;
  }

  char buffer[BUFFER_SIZE] = ">>> Результати пошуку:\n";
  int rows = PQntuples(res);

  if (rows == 0) {
     strcat(buffer, "    Нічого не знайдено\n");
  } else {
     for (int i = 0; i < rows; i++) {
       char line[256];
       snprintf(line, sizeof(line), "    %s (%s)\n", 
                PQgetvalue(res, i, 0),
                PQgetvalue(res, i, 1));
       strncat(buffer, line, BUFFER_SIZE - strlen(buffer) - 1);
     }
  }

  PQclear(res);
  send(sockfd, buffer, strlen(buffer), 0);
}

/* ID користувача по username */
int get_user_id(const char *username) {
  if (!username || strlen(username) == 0)
    return 0;

  const char *paramValues[1] = {username};

  PGresult *res = PQexecParams(db_conn,
                               "SELECT id FROM users WHERE username = $1 LIMIT 1",
                               1, NULL, paramValues, NULL, NULL, 0);

  int user_id = 0;

  if (PQresultStatus(res) == PGRES_TUPLES_OK) {
    if (PQntuples(res) == 1)
      user_id = atoi(PQgetvalue(res, 0, 0));
  } else {
      fprintf(stderr, "Помилка запиту get_user_id: %s\n",
              PQerrorMessage(db_conn));
  }

  PQclear(res);
  return user_id;
}

/* Інформація про користувача */
void get_user_info(int user_id, char *buffer) {
  char user_id_str[32];
  snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);
  const char *paramValues[1] = {user_id_str};

  PGresult *res = PQexecParams(db_conn,
                               "SELECT username, email FROM users WHERE id = $1",
                               1, NULL, paramValues, NULL, NULL, 0);

  if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0) {
    strcpy(buffer, "Користувача не знайдено\n");
    PQclear(res);
    return;
  }

  snprintf(buffer, BUFFER_SIZE,
           ">>> Інформація:\n"
           "    Username: %s\n"
           "    Email: %s\n",
           PQgetvalue(res, 0, 0), PQgetvalue(res, 0, 1));

  PQclear(res);
}

/* Збереження повідомлення */
int save_message(int sender_id, int receiver_id, const char *message, bool is_group) {
    int message_id = 0;
    char sender_str[32], receiver_str[32];
    snprintf(sender_str, sizeof(sender_str), "%d", sender_id);
    snprintf(receiver_str, sizeof(receiver_str), "%d", receiver_id);

    PGresult *res;

    if (is_group) {
        const char *paramValues[2] = {sender_str, message};
        res = PQexecParams(db_conn,
                          "INSERT INTO messages (sender_id, message, is_group) "
                          "VALUES ($1, $2, TRUE) RETURNING id",
                          2, NULL, paramValues, NULL, NULL, 0);
    } else {
        const char *paramValues[3] = {sender_str, receiver_str, message};
        res = PQexecParams(db_conn,
                          "INSERT INTO messages (sender_id, receiver_id, message, is_group) "
                          "VALUES ($1, $2, $3, FALSE) RETURNING id",
                          3, NULL, paramValues, NULL, NULL, 0);
    }

    if (PQresultStatus(res) == PGRES_TUPLES_OK && PQntuples(res) == 1) {
        message_id = atoi(PQgetvalue(res, 0, 0));
    } else {
        fprintf(stderr, "Помилка збереження повідомлення: %s\n", PQerrorMessage(db_conn));
    }

    PQclear(res);
    return message_id;
}

/* Збереження статусу приватного повідомлення */
void create_read_status_private(int message_id, int receiver_id) {
    char msg_id_str[32], receiver_str[32];
    snprintf(msg_id_str, sizeof(msg_id_str), "%d", message_id);
    snprintf(receiver_str, sizeof(receiver_str), "%d", receiver_id);

    const char *paramValues[2] = {msg_id_str, receiver_str};

    PGresult *res = PQexecParams(db_conn,
                                 "INSERT INTO message_reads (message_id, user_id, is_read) "
                                 "VALUES ($1, $2, FALSE)",
                                 2, NULL, paramValues, NULL, NULL, 0);
    PQclear(res);
}

/* Збереження статусу групового повідомлення */
void create_read_status_group(int message_id, int user_id, int is_read) {
    char msg_id_str[32], user_id_str[32], is_read_str[8];
    snprintf(msg_id_str, sizeof(msg_id_str), "%d", message_id);
    snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);
    snprintf(is_read_str, sizeof(is_read_str), "%s", is_read ? "TRUE" : "FALSE");

    const char *paramValues[3] = {msg_id_str, user_id_str, is_read_str};

    PGresult *res;
    if (is_read) {
        res = PQexecParams(db_conn,
                          "INSERT INTO message_reads (message_id, user_id, is_read, read_at) "
                          "VALUES ($1, $2, $3, CURRENT_TIMESTAMP)",
                          3, NULL, paramValues, NULL, NULL, 0);
    } else {
        res = PQexecParams(db_conn,
                          "INSERT INTO message_reads (message_id, user_id, is_read) "
                          "VALUES ($1, $2, $3)",
                          3, NULL, paramValues, NULL, NULL, 0);
    }

    PQclear(res);
}

/* Позначення повідомлення як прочитаного */
void mark_message_read(int message_id, int user_id) {
    char msg_id_str[32], user_id_str[32];
    snprintf(msg_id_str, sizeof(msg_id_str), "%d", message_id);
    snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);

    const char *paramValues[2] = {msg_id_str, user_id_str};

    PGresult *res = PQexecParams(db_conn,
                                 "UPDATE message_reads "
                                 "SET is_read = TRUE, read_at = NOW() "
                                 "WHERE message_id = $1 AND user_id = $2",
                                 2, NULL, paramValues, NULL, NULL, 0);
    PQclear(res);
}

/* Кількість непрочитаних повідомлень */
int get_unread_count(int user_id) {
    char user_id_str[32];
    snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);
    const char *paramValues[1] = {user_id_str};

    PGresult *res = PQexecParams(db_conn,
                                 "SELECT COUNT(*) FROM message_reads "
                                 "WHERE user_id = $1 AND is_read = FALSE",
                                 1, NULL, paramValues, NULL, NULL, 0);

    if (PQresultStatus(res) != PGRES_TUPLES_OK) {
      PQclear(res);
      return 0;
    }

    int count = atoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return count;
}

/* Історія повідомлень */
void get_message_history(int user_id, char *buffer, int limit) {
    if (!buffer) return;

    char user_id_str[32], limit_str[32];
    snprintf(user_id_str, sizeof(user_id_str), "%d", user_id);
    snprintf(limit_str, sizeof(limit_str), "%d", limit);

    const char *paramValues[3] = {user_id_str, user_id_str, limit_str};

    PGresult *res = PQexecParams(db_conn,
                                 "SELECT u.username, m.message, m.created_at, m.is_group "
                                 "FROM messages m "
                                 "JOIN users u ON m.sender_id = u.id "
                                 "WHERE m.is_group = TRUE OR m.sender_id = $1 OR m.receiver_id = $2 "
                                 "ORDER BY m.created_at DESC LIMIT $3",
                                 3, NULL, paramValues, NULL, NULL, 0);

    if (PQresultStatus(res) != PGRES_TUPLES_OK) {
        snprintf(buffer, BUFFER_SIZE, "Помилка отримання історії\n");
        PQclear(res);
        return;
    }

    int rows = PQntuples(res);
    if (rows == 0) {
        snprintf(buffer, BUFFER_SIZE, ">>> Історія повідомлень порожня\n");
        PQclear(res);
        return;
    }

    strcpy(buffer, ">>> Історія повідомлень:\n");

    for (int i = rows - 1; i >= 0; i--) {
        char line[BUFFER_SIZE];
        const char *username = PQgetvalue(res, i, 0);
        const char *message = PQgetvalue(res, i, 1);
        const char *created_at = PQgetvalue(res, i, 2);
        const char *is_group = PQgetvalue(res, i, 3);

        const char *type = (is_group && is_group[0] == 't') ? "[Групове]" : "[Приватне]";

        snprintf(line, sizeof(line), "%s %s [%s]: %s\n", type, username, created_at, message);
        strncat(buffer, line, BUFFER_SIZE - strlen(buffer) - 1);
    }

    PQclear(res);
}


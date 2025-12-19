#include <gtk/gtk.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include "../../include/common.h"

/* Глобальні змінні UI  */
GtkWidget      *stack;
GtkWidget      *login_page;
GtkWidget      *register_page;
GtkWidget      *chat_page;
GtkWidget      *entry_username;
GtkWidget      *entry_password;
GtkWidget      *entry_reg_username;
GtkWidget      *entry_reg_password;
GtkWidget      *entry_reg_email;
GtkWidget      *entry_message;
GtkWidget      *text_view_chat;
GtkTextBuffer  *buffer_chat;

/* Мережа та потоки */
int sockfd = -1;
pthread_t recv_thread = 0;
volatile int leave_flag = 0;
volatile int thread_running = 0;

/* Стан авторизації */
typedef enum {
  AUTH_WAIT_MODE,
  AUTH_WAIT_USERNAME,
  AUTH_WAIT_PASSWORD,
  AUTH_DONE,
  AUTH_REGISTER_SUCCESS
} AuthState;

volatile AuthState auth_state = AUTH_WAIT_MODE;

/*  Додавання рядка в GtkTextBuffer */
gboolean append_message_idle(gpointer data) {
  char *msg = (char *)data;
  if (!msg) 
    return FALSE;
  
  /* Перетворити на валідний UTF-8 (повертає новий буфер) */
  char *cleaned = g_utf8_make_valid(msg, -1);

  GtkTextIter end;
  gtk_text_buffer_get_end_iter(buffer_chat, &end);
  gtk_text_buffer_insert(buffer_chat, &end, cleaned, -1);

  g_free(cleaned);
  g_free(msg);
  return FALSE;
}

/* Допоміжний idle callback для переключення UI у чат */
gboolean switch_to_chat_idle(gpointer data) {
  gtk_stack_set_visible_child_name(GTK_STACK(stack), "chat");
  return FALSE;
}

/* Допоміжний idle callback для переключення UI на логін */
gboolean switch_to_login_idle(gpointer data) {
  gtk_stack_set_visible_child_name(GTK_STACK(stack), "login");
 
  leave_flag = 1;
 
  if (sockfd >= 0) {
    shutdown(sockfd, SHUT_RDWR);
    usleep(50 * 1000);
    close(sockfd);
    sockfd = -1;
  }
 
  int timeout = 100;
  for (; thread_running && timeout > 0 ;) {
    usleep(10 * 1000);
    timeout--;
  }
 
  return FALSE;
}

/* Потік отримання повідомлень від сервера */
void *receive_thread_func(void *arg) {
  char buf[BUFFER_SIZE];
  thread_running = 1;

  for (; !leave_flag ;) {
    int n = recv(sockfd, buf, sizeof(buf) - 1, 0);
    if (n < 0) {
      if (errno == EINTR)
        continue;
      
      if (!leave_flag) 
        perror("recv");
     
      break;
    }
    if (n == 0) {
      if (!leave_flag)
        g_idle_add(append_message_idle, g_strdup(">>> З'єднання закрито сервером\n"));
      
      break;
    }

    buf[n] = '\0';
    char *msg = g_strdup(buf);

    /* Якщо ще не завершено автентифікацію */
    if (auth_state != AUTH_DONE) {
      if (strstr(buf, "LOGIN") || strstr(buf, "REGISTER") ||
        strstr(buf, "Username") || strstr(buf, "Password") || 
        strstr(buf, "Email") || strstr(buf, "Full name")) {
        g_free(msg);
        continue;
      }

      /* Сервер підтвердив логін */
      if (strstr(buf, "Вітаємо") && auth_state != AUTH_REGISTER_SUCCESS) {
        auth_state = AUTH_DONE;

        g_idle_add(append_message_idle, g_strdup(buf));
        g_idle_add(switch_to_chat_idle, NULL);

        g_free(msg);
        continue;
      }

      /* Сервер підтвердив реєстрацію */
      if (strstr(buf, "успішна") || strstr(buf, "зареєстровано")) {
        auth_state = AUTH_REGISTER_SUCCESS;

        g_idle_add(append_message_idle, g_strdup(buf));
        g_idle_add(switch_to_login_idle, NULL);

        g_free(msg);
        
        leave_flag = 1;
        break;
      }

      /* Помилки під час авторизації показуємо */
      if (strstr(buf, "Помилка") || strstr(buf, "Невірний")) {
        g_idle_add(append_message_idle, msg);
        continue;
      }

      g_free(msg);
      continue;
    }
      
      /* Якщо авторизація пройдена — показуємо повідомлення */
      g_idle_add(append_message_idle, msg);
  }

  thread_running = 0;
  recv_thread = 0;
  return NULL;
}

/* Підключення до сервера */
static int connect_to_server(void) {
  if (sockfd != -1) {
    close(sockfd);
    sockfd = -1;
  }
  
  sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sockfd < 0) {
    perror("socket");
    return 0;
  }

  struct sockaddr_in server_addr;
  server_addr.sin_family  = AF_INET;
  server_addr.sin_port    = htons(PORT);

  if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
    perror("inet_pton");
    close(sockfd);
    sockfd = -1;
    return 0;
  }

  if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
    perror("connect");
    close(sockfd);
    sockfd = -1;
    return 0;
  }

  return 1;
}

/* Обробник кнопки Login */
void on_login_button_clicked(GtkButton *btn, gpointer user_data) {
  const char *username = gtk_entry_get_text(GTK_ENTRY(entry_username));
  const char *password = gtk_entry_get_text(GTK_ENTRY(entry_password));

  if (!username || strlen(username) < 1 || !password || strlen(password) < 1) {
    GtkWidget *d = gtk_message_dialog_new(NULL,
        GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
        "Введіть username і password");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return;
  }

  if (!connect_to_server()) {
    GtkWidget *d = gtk_message_dialog_new(NULL,
        GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
        "Не вдалося підключитися до сервера");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return;
  }

  /* Відправити LOGIN */
  send(sockfd, "LOGIN\n", strlen("LOGIN\n"), 0);
  usleep(100 * 1000);

  /* Username */
  char ubuf[NAME_LEN];
  snprintf(ubuf, sizeof(ubuf), "%s\n", username);
  send(sockfd, ubuf, strlen(ubuf), 0);
  usleep(100 * 1000);

  /* Password */
  char pbuf[PSSWD_LEN];
  snprintf(pbuf, sizeof(pbuf), "%s\n", password);
  send(sockfd, pbuf, strlen(pbuf), 0);

  auth_state = AUTH_WAIT_MODE;
  leave_flag = 0;

  /* Запустити потік прийому */
  if (recv_thread == 0 && !thread_running) {
    if (pthread_create(&recv_thread, NULL, receive_thread_func, NULL) != 0) {
      perror("pthread_create");
      close(sockfd);
      sockfd = -1;
      return;
    }
    pthread_detach(recv_thread);
  }

  gtk_stack_set_visible_child_name(GTK_STACK(stack), "login");
  gtk_text_buffer_set_text(buffer_chat, ">>> Чекаємо підтвердження від сервера...\n", -1);
}

/* Обробник кнопки Register */
void on_register_button_clicked(GtkButton *btn, gpointer user_data) {
  const char *username = gtk_entry_get_text(GTK_ENTRY(entry_reg_username));
  const char *password = gtk_entry_get_text(GTK_ENTRY(entry_reg_password));
  const char *email = gtk_entry_get_text(GTK_ENTRY(entry_reg_email));

  if (!username || strlen(username) < 2 || !password || strlen(password) < 2) {
    GtkWidget *d = gtk_message_dialog_new(NULL,
        GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
        "Username та пароль мають бути не менше 2 символів");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return;
  }

  if (!email || strlen(email) < 3) {
    GtkWidget *d = gtk_message_dialog_new(NULL,
        GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
        "Введіть email адресу (мінімум 3 символи)");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return;
  }

  if (!connect_to_server()) {
    GtkWidget *d = gtk_message_dialog_new(NULL,
        GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
        "Не вдалося підключитися до сервера");
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    return;
  }

  /* Відправити REGISTER */
  send(sockfd, "REGISTER\n", strlen("REGISTER\n"), 0);
  usleep(100 * 1000);

  /* Username */
  char ubuf[NAME_LEN];
  snprintf(ubuf, sizeof(ubuf), "%s\n", username);
  send(sockfd, ubuf, strlen(ubuf), 0);
  usleep(100 * 1000);

  /* Password */
  char pbuf[PSSWD_LEN];
  snprintf(pbuf, sizeof(pbuf), "%s\n", password);
  send(sockfd, pbuf, strlen(pbuf), 0);
  usleep(100 * 1000);

  /* Email */
  char ebuf[EMAIL_LEN];
  snprintf(ebuf, sizeof(ebuf), "%s\n", email);
  send(sockfd, ebuf, strlen(ebuf), 0);

  auth_state = AUTH_WAIT_MODE;
  leave_flag = 0;

  /* Запустити потік прийому */
  if (recv_thread == 0 && !thread_running) {
    if (pthread_create(&recv_thread, NULL, receive_thread_func, NULL) != 0) {
      perror("pthread_create");
      close(sockfd);
      sockfd = -1;
      return;
    }

    pthread_detach(recv_thread);
  }

  gtk_stack_set_visible_child_name(GTK_STACK(stack), "register");
  gtk_text_buffer_set_text(buffer_chat, ">>> Реєстрація... Чекаємо відповідь від сервера...\n", -1);
}

/* Відправити повідомлення в чат */
void on_send_button_clicked(GtkButton *btn, gpointer user_data) {
  if (auth_state != AUTH_DONE)
    return;

  const char *text = gtk_entry_get_text(GTK_ENTRY(entry_message));
  if (!text || strlen(text) == 0)
    return;

  send(sockfd, text, strlen(text), 0);
  gtk_entry_set_text(GTK_ENTRY(entry_message), "");
}

/* Показати сторінку реєстрації */
void on_show_register_clicked(GtkButton *btn, gpointer user_data) {
  gtk_stack_set_visible_child_name(GTK_STACK(stack), "register");
}

/* Повернутися до логіну */
void on_back_to_login_clicked(GtkButton *btn, gpointer user_data) {
  gtk_stack_set_visible_child_name(GTK_STACK(stack), "login");
}

/* Побудова UI: Login сторінка */
GtkWidget *create_login_page(void) {
  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width(GTK_CONTAINER(vbox), 12);

  GtkWidget *lbl = gtk_label_new("<b>Login</b>");
  gtk_label_set_use_markup(GTK_LABEL(lbl), TRUE);
  gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 4);

  GtkWidget *huser = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *luser = gtk_label_new("Username:");
  gtk_box_pack_start(GTK_BOX(huser), luser, FALSE, FALSE, 6);
  entry_username = gtk_entry_new();
  gtk_box_pack_start(GTK_BOX(huser), entry_username, TRUE, TRUE, 6);
  gtk_box_pack_start(GTK_BOX(vbox), huser, FALSE, FALSE, 0);

  GtkWidget *hpass = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *lpass = gtk_label_new("Password:");
  gtk_box_pack_start(GTK_BOX(hpass), lpass, FALSE, FALSE, 6);
  entry_password = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(entry_password), FALSE);
  gtk_box_pack_start(GTK_BOX(hpass), entry_password, TRUE, TRUE, 6);
  gtk_box_pack_start(GTK_BOX(vbox), hpass, FALSE, FALSE, 0);

  GtkWidget *btn_login = gtk_button_new_with_label("Login");
  g_signal_connect(btn_login, "clicked", G_CALLBACK(on_login_button_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(vbox), btn_login, FALSE, FALSE, 6);

  GtkWidget *btn_show_register = gtk_button_new_with_label("Register");
  g_signal_connect(btn_show_register, "clicked", G_CALLBACK(on_show_register_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(vbox), btn_show_register, FALSE, FALSE, 6);

  return vbox;
}

/* Побудова UI: Register сторінка */
GtkWidget *create_register_page(void) {
  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width(GTK_CONTAINER(vbox), 12);

  GtkWidget *lbl = gtk_label_new("<b>Register</b>");
  gtk_label_set_use_markup(GTK_LABEL(lbl), TRUE);
  gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 4);

  /* Username */
  GtkWidget *huser = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *luser = gtk_label_new("Username:");
  gtk_box_pack_start(GTK_BOX(huser), luser, FALSE, FALSE, 6);
  entry_reg_username = gtk_entry_new();
  gtk_box_pack_start(GTK_BOX(huser), entry_reg_username, TRUE, TRUE, 6);
  gtk_box_pack_start(GTK_BOX(vbox), huser, FALSE, FALSE, 0);

  /* Password */
  GtkWidget *hpass = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *lpass = gtk_label_new("Password:");
  gtk_box_pack_start(GTK_BOX(hpass), lpass, FALSE, FALSE, 6);
  entry_reg_password = gtk_entry_new();
  gtk_entry_set_visibility(GTK_ENTRY(entry_reg_password), FALSE);
  gtk_box_pack_start(GTK_BOX(hpass), entry_reg_password, TRUE, TRUE, 6);
  gtk_box_pack_start(GTK_BOX(vbox), hpass, FALSE, FALSE, 0);

  /* Email */
  GtkWidget *hemail = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *lemail = gtk_label_new("Email:");
  gtk_box_pack_start(GTK_BOX(hemail), lemail, FALSE, FALSE, 6);
  entry_reg_email = gtk_entry_new();
  gtk_box_pack_start(GTK_BOX(hemail), entry_reg_email, TRUE, TRUE, 6);
  gtk_box_pack_start(GTK_BOX(vbox), hemail, FALSE, FALSE, 0);

  /* Кнопки */
  GtkWidget *hbox_btns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  
  GtkWidget *btn_back = gtk_button_new_with_label("Back");
  g_signal_connect(btn_back, "clicked", G_CALLBACK(on_back_to_login_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(hbox_btns), btn_back, TRUE, TRUE, 0);

  GtkWidget *btn_register = gtk_button_new_with_label("Register");
  g_signal_connect(btn_register, "clicked", G_CALLBACK(on_register_button_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(hbox_btns), btn_register, TRUE, TRUE, 0);

  gtk_box_pack_start(GTK_BOX(vbox), hbox_btns, FALSE, FALSE, 6);

  return vbox;
}

/* Побудова UI: Chat сторінка */
GtkWidget *create_chat_page(void) {
  GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width(GTK_CONTAINER(vbox), 8);

  text_view_chat = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view_chat), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view_chat), GTK_WRAP_WORD_CHAR);
  buffer_chat = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view_chat));

  GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
  gtk_container_add(GTK_CONTAINER(scroll), text_view_chat);
  gtk_widget_set_vexpand(scroll, TRUE);
  gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 0);

  GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  entry_message = gtk_entry_new();
  gtk_box_pack_start(GTK_BOX(hbox), entry_message, TRUE, TRUE, 0);
  g_signal_connect(entry_message, "activate", G_CALLBACK(on_send_button_clicked), NULL);

  GtkWidget *send_btn = gtk_button_new_with_label("Send");
  g_signal_connect(send_btn, "clicked", G_CALLBACK(on_send_button_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(hbox), send_btn, FALSE, FALSE, 0);

  gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 0);

  return vbox;
}

/* Дія при закритті вікна */
void on_main_window_destroy(GtkWidget *w, gpointer d) {
  leave_flag = 1;
  
  if (sockfd >= 0) {
    if (auth_state == AUTH_DONE)
      send(sockfd, "/quit", strlen("/quit"), 0);
    
    shutdown(sockfd, SHUT_RDWR);
    usleep(100 * 1000);
    
    close(sockfd);
    sockfd = -1;
  }
  
  gtk_main_quit();
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);

  /* Головне вікно */
  GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(window), "GTK Messenger");
  gtk_window_set_default_size(GTK_WINDOW(window), 640, 480);
  g_signal_connect(window, "destroy", G_CALLBACK(on_main_window_destroy), NULL);

  /* Stack сторінок */
  stack = gtk_stack_new();
  gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);

  login_page = create_login_page();
  register_page = create_register_page();
  chat_page  = create_chat_page();

  gtk_stack_add_named(GTK_STACK(stack), login_page, "login");
  gtk_stack_add_named(GTK_STACK(stack), register_page, "register");
  gtk_stack_add_named(GTK_STACK(stack), chat_page,  "chat");

  gtk_stack_set_visible_child_name(GTK_STACK(stack), "login");

  gtk_container_add(GTK_CONTAINER(window), stack);
  gtk_widget_show_all(window);

  gtk_main();

  return 0;
}

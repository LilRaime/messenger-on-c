#ifndef CLIENT_GTK_H
#define CLIENT_GTK_H

#include <gtk/gtk.h>

extern GtkWidget *text_view_chat;
extern GtkTextBuffer *buffer_chat;

void append_message(const char *text);
gboolean switch_to_chat_idle(gpointer data);
gboolean switch_to_login_idle(gpointer data);
void *receive_thread_func(void *arg);
static int connect_to_server(void);
void on_login_button_clicked(GtkButton *btn, gpointer user_data);
void on_register_button_clicked(GtkButton *btn, gpointer user_data);
void on_send_button_clicked(GtkButton *btn, gpointer user_data);
void on_show_register_clicked(GtkButton *btn, gpointer user_data);
void on_back_to_login_clicked(GtkButton *btn, gpointer user_data);
GtkWidget *create_login_page(void);
GtkWidget *create_register_page(void);
GtkWidget *create_chat_page(void);
void on_main_window_destroy(GtkWidget *w, gpointer d);

#endif


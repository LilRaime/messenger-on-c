# C messenger

Простий месенджер написаний на C, з використанням TCP сокетів, багатопотоковості, 
PostrgreSQL та GTK3.

## Запуск проєкту

1. **Встановити** GTK та PostgreSQL

2. **Клонувати репозиторій**
   ```bash
   git clone https://github.com/LilRaime/messenger-on-c
   cd messenger-on-c

3. **Створити базу даних**
   ```bash
   psql -U postgres -c "CREATE DATABASE messenger_db;"
   psql -U postgres -d messenger_db -f schema.sql

4. **Скомпілювати проєкт**
   ```bash
   make
   
5. **Результат компіляції 3 файли: ./server, ./client, ./client_gtk**   

## Структура бази даних

### Таблиця users:
- id
- username
- password
- email
- is_online
- created_at
- last_login

### Таблиця messages:
- id
- sender_id
- receiver_id
- message
- is_group
- created_at

### Таблиця message_reads:
- id
- user_id
- is_read
- read_at

## Технології
- C
- PostgreSQL
- GTK3


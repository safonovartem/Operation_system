
#include <iostream>
#include <cstring>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstdlib>

using namespace std;

const char* SOCKET_PATH = "./echo.server";

int server_socket = -1;
int client_socket = -1;

// Отправка всех данных, даже если send отправил только часть
bool send_all(int fd, const string& data)
{
    size_t total = 0;

    while (total < data.size())
    {
        ssize_t sent = send(
            fd,
            data.data() + total,
            data.size() - total,
            MSG_NOSIGNAL
        );

        if (sent <= 0)
            return false;

        total += sent;
    }

    return true;
}

// Приём одной строки до символа '\n'
bool recv_line(int fd, string& message)
{
    message.clear();

    while (true)
    {
        char c;

        ssize_t received = recv(fd, &c, 1, 0);

        if (received <= 0)
            return false;

        if (c == '\n')
            return true;

        if (message.size() >= 4096)
            return false;

        message += c;
    }
}

// Обработчик SIGINT родительского процесса
void parent_signal_handler(int signal_number)
{
    if (server_socket != -1)
        close(server_socket);

    unlink(SOCKET_PATH);

    const char msg[] = "\nServer shutdown\n";
    write(STDOUT_FILENO, msg, sizeof(msg) - 1);

    _exit(0);
}

// Обработчик SIGINT дочернего процесса
void child_signal_handler(int signal_number)
{
    if (client_socket != -1)
        close(client_socket);

    const char msg[] = "\nClient shutdown\n";
    write(STDOUT_FILENO, msg, sizeof(msg) - 1);

    _exit(0);
}

int main()
{
    // Настройка обработки SIGINT
    struct sigaction sa_parent {};
    sa_parent.sa_handler = parent_signal_handler;
    sigemptyset(&sa_parent.sa_mask);
    sa_parent.sa_flags = 0;

    sigaction(SIGINT, &sa_parent, nullptr);

    // 1. Создание серверного сокета
    server_socket = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_socket == -1)
    {
        perror("socket");
        return 1;
    }

    cout << "Create socket, ID = "
         << server_socket << endl;

    // 2. Удаление старого файла-адреса
    unlink(SOCKET_PATH);

    // 3. Заполнение адреса сервера
    struct sockaddr_un server_address {};

    server_address.sun_family = AF_UNIX;

    strncpy(
        server_address.sun_path,
        SOCKET_PATH,
        sizeof(server_address.sun_path) - 1
    );

    // 4. Привязка сокета к адресу
    if (bind(
        server_socket,
        (struct sockaddr*)&server_address,
        sizeof(server_address)
    ) == -1)
    {
        perror("bind");
        close(server_socket);
        unlink(SOCKET_PATH);
        return 1;
    }

    cout << "socket bounded..." << endl;

    // 5. Перевод сокета в режим прослушивания
    if (listen(server_socket, 5) == -1)
    {
        perror("listen");
        close(server_socket);
        unlink(SOCKET_PATH);
        return 1;
    }

    cout << "Socket listened..." << endl;

    // Автоматическое удаление завершившихся дочерних процессов
    struct sigaction sa_child {};
    sa_child.sa_handler = SIG_IGN;
    sigemptyset(&sa_child.sa_mask);
    sa_child.sa_flags = SA_NOCLDWAIT;

    sigaction(SIGCHLD, &sa_child, nullptr);

    // 6. Бесконечный цикл приёма клиентов
    while (true)
    {
        int new_client = accept(
            server_socket,
            nullptr,
            nullptr
        );

        if (new_client == -1)
        {
            continue;
        }

        cout << "New client comming..." << endl;

        // Создание дочернего процесса
        pid_t pid = fork();

        if (pid == -1)
        {
            perror("fork");
            close(new_client);
            continue;
        }

        if (pid == 0)
        {
            // ДОЧЕРНИЙ ПРОЦЕСС

            // Настраиваем свой обработчик SIGINT
            struct sigaction sa_child_int {};
            sa_child_int.sa_handler = child_signal_handler;
            sigemptyset(&sa_child_int.sa_mask);
            sa_child_int.sa_flags = 0;

            sigaction(SIGINT, &sa_child_int, nullptr);

            // Закрываем ненужный серверный сокет
            close(server_socket);

            // Работаем с конкретным клиентом
            client_socket = new_client;

            while (true)
            {
                string message;

                // Приём сообщения
                if (!recv_line(client_socket, message))
                    break;

                cout << "Recieve from client: "
                     << message << endl;

                cout << "message length = "
                     << message.size() << endl;

                // Формирование ответа
                string response = "Echo - " + message;

                // Отправка ответа
                response += '\n';

                if (!send_all(client_socket, response))
                    break;

                cout << "Send to client: Echo - "
                     << message << endl;
            }

            close(client_socket);

            cout << "Client disconnected" << endl;

            _exit(0);
        }
        else
        {
            // РОДИТЕЛЬСКИЙ ПРОЦЕСС

            // Закрываем копию клиентского сокета.
            // Дальше с клиентом работает дочерний процесс.
            close(new_client);
        }
    }

    return 0;
}

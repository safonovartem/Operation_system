
#include <iostream>
#include <cstring>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

using namespace std;

const char* SOCKET_PATH = "./echo.server";

// Отправка всех данных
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

// Приём одной строки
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

int main()
{
    // 1. Создание сокета
    int client_socket = socket(AF_UNIX, SOCK_STREAM, 0);

    if (client_socket == -1)
    {
        perror("socket");
        return 1;
    }

    cout << "Create socket, ID = "
         << client_socket << endl;

    // 2. Заполнение адреса сервера
    struct sockaddr_un server_address {};

    server_address.sun_family = AF_UNIX;

    strncpy(
        server_address.sun_path,
        SOCKET_PATH,
        sizeof(server_address.sun_path) - 1
    );

    // 3. Подключение к серверу
    if (connect(
        client_socket,
        (struct sockaddr*)&server_address,
        sizeof(server_address)
    ) == -1)
    {
        perror("connect");
        close(client_socket);
        return 1;
    }

    cout << "socket connected..." << endl;

    // 4. Цикл отправки и получения сообщений
    while (true)
    {
        string message;

        cout << ">";
        getline(cin, message);

        // Пустая строка означает завершение работы
        if (message.empty())
            break;

        // Отправляем сообщение серверу
        cout << "Send to server: "
             << message << endl;

        cout << "msg length = "
             << message.size() << endl;

        if (!send_all(client_socket, message + '\n'))
        {
            cout << "Send error or server disconnected"
                 << endl;
            break;
        }

        // Получаем ответ сервера
        string response;

        if (!recv_line(client_socket, response))
        {
            cout << "Server disconnected" << endl;
            break;
        }

        cout << "Recieve from server: "
             << response << endl;
    }

    // 5. Закрытие сокета
    close(client_socket);

    cout << "Client shutdown" << endl;

    return 0;
}

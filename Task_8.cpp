
#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>
#include <cerrno>

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>

using namespace std;

// Ключ очереди сообщений
const key_t QUEUE_KEY = 1234;

// Максимальный размер сообщения
const int MAX_SIZE = 4096;

// Структура сообщения
struct Message {
    long mtype;
    char mtext[MAX_SIZE];
};

// Получение идентификатора существующей очереди
int getQueue() {
    int queue_id = msgget(QUEUE_KEY, 0);

    if (queue_id == -1) {
        perror("Ошибка доступа к очереди");
        return -1;
    }

    return queue_id;
}

// Создание очереди
int createQueue() {
    int queue_id = msgget(
        QUEUE_KEY,
        IPC_CREAT | IPC_EXCL | 0666
    );

    if (queue_id == -1) {
        perror("Ошибка создания очереди");
        return 1;
    }

    cout << "Очередь успешно создана!" << endl;

    return 0;
}

// Отправка сообщения
int sendMessage(int queue_id, long type) {

    string text;
    string line;

    cout << "Введите сообщение." << endl;
    cout << "Для завершения ввода нажмите Enter на пустой строке."
         << endl;

    // Получаем многострочное сообщение
    while (true) {
        getline(cin, line);

        if (line.empty()) {
            break;
        }

        text += line + "\n";

        if (text.size() >= MAX_SIZE) {
            cerr << "Сообщение слишком длинное!" << endl;
            return 1;
        }
    }

    if (text.empty()) {
        cerr << "Нельзя отправить пустое сообщение!" << endl;
        return 1;
    }

    // Создаём структуру сообщения
    Message message{};

    message.mtype = type;

    strncpy(
        message.mtext,
        text.c_str(),
        MAX_SIZE - 1
    );

    message.mtext[MAX_SIZE - 1] = '\0';

    // Отправляем сообщение в очередь
    if (msgsnd(
        queue_id,
        &message,
        strlen(message.mtext) + 1,
        IPC_NOWAIT
    ) == -1) {

        perror("Ошибка отправки сообщения");
        return 1;
    }

    cout << "Сообщение успешно отправлено!" << endl;

    return 0;
}

// Чтение сообщения
int receiveMessage(int queue_id, long type, bool return_message) {

    Message message{};

    // Получаем сообщение из очереди
    ssize_t received = msgrcv(
        queue_id,
        &message,
        sizeof(message.mtext) - 1,
        type,
        IPC_NOWAIT | MSG_NOERROR
    );

    if (received == -1) {
        perror("Ошибка чтения сообщения");
        return 1;
    }

    // Завершаем строку
    message.mtext[received] = '\0';

    cout << "Получено сообщение:" << endl;
    cout << "Тип сообщения: " << message.mtype << endl;
    cout << message.mtext << endl;

    // Если выбран режим чтения без удаления,
    // возвращаем сообщение обратно в очередь
    if (return_message) {

        if (msgsnd(
            queue_id,
            &message,
            received,
            IPC_NOWAIT
        ) == -1) {

            perror("Ошибка возврата сообщения в очередь");
            return 1;
        }

        cout << "Сообщение возвращено в очередь!" << endl;
    }

    return 0;
}

// Удаление очереди
int deleteQueue(int queue_id) {

    if (msgctl(queue_id, IPC_RMID, nullptr) == -1) {
        perror("Ошибка удаления очереди");
        return 1;
    }

    cout << "Очередь сообщений успешно удалена!" << endl;

    return 0;
}

int main(int argc, char* argv[]) {

    // Проверяем количество аргументов
    if (argc < 2) {
        cout << "Использование:" << endl;
        cout << "./a.out c" << endl;
        cout << "./a.out s <type>" << endl;
        cout << "./a.out r <type>" << endl;
        cout << "./a.out p <type>" << endl;
        cout << "./a.out d" << endl;

        return 1;
    }

    string mode = argv[1];

    // Режим создания очереди
    if (mode == "c") {
        if (argc != 2) {
            cerr << "Неверное количество аргументов!" << endl;
            return 1;
        }

        return createQueue();
    }

    // Режимы, которым необходим тип сообщения
    if (mode == "s" || mode == "r" || mode == "p") {

        if (argc != 3) {
            cerr << "Укажите тип сообщения!" << endl;
            return 1;
        }

        char* end;
        errno = 0;

        long type = strtol(argv[2], &end, 10);

        if (errno != 0 || *end != '\0' || type <= 0) {
            cerr << "Некорректный тип сообщения!" << endl;
            return 1;
        }

        // Получаем доступ к очереди
        int queue_id = getQueue();

        if (queue_id == -1) {
            return 1;
        }

        if (mode == "s") {
            return sendMessage(queue_id, type);
        }

        if (mode == "r") {
            return receiveMessage(queue_id, type, false);
        }

        if (mode == "p") {
            return receiveMessage(queue_id, type, true);
        }
    }

    // Режим удаления очереди
    if (mode == "d") {

        if (argc != 2) {
            cerr << "Неверное количество аргументов!" << endl;
            return 1;
        }

        int queue_id = getQueue();

        if (queue_id == -1) {
            return 1;
        }

        return deleteQueue(queue_id);
    }

    cerr << "Неизвестный режим работы!" << endl;

    return 1;
}

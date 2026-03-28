// pract13.cpp : Этот файл содержит функцию "main". Здесь начинается и заканчивается выполнение программы.
//

#include <iostream>
#include <thread>
#include <mutex>
#include <ctime>
#include <string>
#include <chrono>
#include <locale>

// Структура босса
struct Bayum {
    long long health = 9000000000; // здоровье
    int resist = 44; // сопротивление атакам
    int damage = 73843; // урон обычной атакой
    int specialDamage = 150000; // урон спецатакой
    int attackCooldown = 5; // время между обычными атаками (сек)
    int specialCooldown = 10; // время между спецатаками (сек)
};

// Структура игрока
struct Player {
    long long health = 500000; // здоровье игрока
    int damage = 12000; // урон обычной атакой
    int specialDamage = 30000; // урон спецприёмом (опционально)
    int attackCooldown = 2; // время между обычными атаками (сек)
    int specialCooldown = 5; // время между спецатаками (сек)
    int defense = 20; // защита игрока (уменьшает урон босса)
    int dodgeChance = 15; // шанс уклониться от атаки босса (%)
    char name[64]; // имя игрока (для логов)
};

Bayum bayum;
Player players[10];
long long playersDamage[10];
int playersCount = 0;
std::recursive_mutex myMutex; // чтобы можно было захватить мьютекс несколько раз без блокировки
bool playing = true;
int alivePlayersCount = 0;

// Функция для рандома
int getRandom(int max) {
    return rand() % max;
}

// Метод для вывода сообщений
void displayMessage(const std::string& message) {
    std::lock_guard<std::recursive_mutex> lock(myMutex); // для снятия блокировки мьютекса
    std::cout << message << "\n";
}

// Перегрузка для char
void displayMessage(const char* message) {
    displayMessage(std::string(message));
}

// Обычная атака босса
void bayumNormAttack() {
    if (bayum.health <= 0) return;

    // Найти живых игроков
    int aliveIndices[10];
    int aliveCount = 0;

    for (int i = 0; i < playersCount; i++) {
        if (players[i].health > 0) {
            aliveIndices[aliveCount++] = i;
        }
    }

    if (aliveCount == 0) return;

    // Выбор случайной цели
    int targetIndex = aliveIndices[getRandom(aliveCount)];
    Player& target = players[targetIndex];

    // Проверка уклонения
    if (getRandom(100) < target.dodgeChance) {
        displayMessage("[Bayum] Промахнулся по " + std::string(target.name) + " (Уклонение!)");
        return;
    }

    // Расчет урона
    int effectiveDamage = bayum.damage * (100 - target.defense) / 100;

    target.health -= effectiveDamage;

    displayMessage("[Bayum] Атаковал " + std::string(target.name) + " на " +
        std::to_string(effectiveDamage) + " HP. (Осталось: " +
        std::to_string(target.health) + ")");

    if (target.health <= 0) {
        target.health = 0;
        alivePlayersCount--;
        displayMessage("[info] " + std::string(target.name) + " погиб!");
    }
}

// Специальная атака босса
void bayumSpecAttack() {
    if (bayum.health <= 0) return;

    displayMessage("[Bayum] СПЕЦИАЛЬНАЯ АТАКА!");

    // Расчет множителя урона
    double factor = 1.0 - 0.05 * (playersCount - 1);
    if (factor < 0) factor = 0;

    long long baseDamage = (long long)(bayum.specialDamage * factor);

    for (int i = 0; i < playersCount; ++i) {
        if (players[i].health <= 0) continue;

        Player& target = players[i];

        // Проверка уклонения
        if (getRandom(100) < target.dodgeChance) {
            displayMessage("[Bayum Special] " + std::string(target.name) + " уклонился от массового удара!");
            continue;
        }

        int effectiveDamage = (int)(baseDamage * (100 - target.defense) / 100);
        target.health -= effectiveDamage;

        displayMessage("[Bayum Special] " + std::string(target.name) + " получил " +
            std::to_string(effectiveDamage) + " урона. (Осталось: " +
            std::to_string(target.health) + ")");

        if (target.health <= 0) {
            target.health = 0;
            alivePlayersCount--;
            displayMessage("[info] " + std::string(target.name) + " погиб от спецатаки!");
        }
    }

    displayMessage("[event] Bayum использует спецатаку и будит всех игроков!");
}

// Атака игрока по боссу
void playerAttack(int playerId) {
    Player& me = players[playerId];

    // Расчет урона с учетом сопротивления босса
    int effectiveDamage = me.damage * (100 - bayum.resist) / 100;

    bayum.health -= effectiveDamage;
    playersDamage[playerId] += effectiveDamage;

    displayMessage(std::string(me.name) + " атакует Bayum на " +
        std::to_string(effectiveDamage) + " HP. (HP Bayum: " +
        std::to_string(bayum.health) + ")");

    if (bayum.health <= 0) {
        bayum.health = 0;
        displayMessage("BAYUM ПОГИБ! ПОБЕДА ИГРОКОВ!");
        playing = false;
    }
}

// Спецатака игрока
void playerSpecAttack(int playerId) {
    Player& me = players[playerId];

    int effectiveDamage = me.specialDamage * (100 - bayum.resist) / 100;

    bayum.health -= effectiveDamage;
    playersDamage[playerId] += effectiveDamage;

    displayMessage(std::string(me.name) + " использует СПЕЦПРИЕМ на " +
        std::to_string(effectiveDamage) + " HP!");

    if (bayum.health <= 0) {
        bayum.health = 0;
        displayMessage("BAYUM ПОГИБ! ПОБЕДА ИГРОКОВ!");
        playing = false;
    }
}

// Поток босса
void bayumThread() {
    int timer = 0;
    while (playing && alivePlayersCount > 0 && bayum.health > 0) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        timer++;

        if (timer % bayum.attackCooldown == 0) {
            std::lock_guard<std::recursive_mutex> lock(myMutex);
            if (bayum.health > 0 && alivePlayersCount > 0)
                bayumNormAttack();
        }

        if (timer % bayum.specialCooldown == 0) {
            std::lock_guard<std::recursive_mutex> lock(myMutex);
            if (bayum.health > 0 && alivePlayersCount > 0)
                bayumSpecAttack();
        }
    }
    playing = false;
}

// Поток игрока
void playerThread(int id) {
    int timer = 0;

    while (playing && players[id].health > 0 && bayum.health > 0) {
        std::this_thread::sleep_for(std::chrono::seconds(1));

        {
            std::lock_guard<std::recursive_mutex> lock(myMutex);
            if (!playing || players[id].health <= 0 || bayum.health <= 0) break;
        }

        timer++;

        // Обычная атака
        if (timer % players[id].attackCooldown == 0) {
            std::lock_guard<std::recursive_mutex> lock(myMutex);
            if (playing && bayum.health > 0)
                playerAttack(id);
        }

        // Спецатака
        if (timer % players[id].specialCooldown == 0) {
            std::lock_guard<std::recursive_mutex> lock(myMutex);
            if (playing && bayum.health > 0)
                playerSpecAttack(id);
        }
    }
}

// Сортировка пузырьком для топ-3 по урону
void sortByDamage(int indices[], int count) {
    for (int i = 0; i < count - 1; ++i) {
        for (int j = 0; j < count - i - 1; ++j) {
            if (playersDamage[indices[j]] < playersDamage[indices[j + 1]]) {
                int temp = indices[j];
                indices[j] = indices[j + 1];
                indices[j + 1] = temp;
            }
        }
    }
}

// Копирование имени в char[]
void copyName(char* dest, const std::string& src) {
    int i = 0;
    while (i < (int)src.length() && i < 63) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

int main()
{
    setlocale(LC_ALL, "Russian");
    srand(time(0));

    std::cout << "Введите количество игроков (1-10): ";
    std::cin >> playersCount;

    if (playersCount < 1) playersCount = 1;
    if (playersCount > 10) playersCount = 10;

    // Инициализация
    alivePlayersCount = playersCount;

    for (int i = 0; i < 10; ++i) {
        playersDamage[i] = 0;
    }

    for (int i = 0; i < playersCount; ++i) {
        // Сброс параметров игрока
        players[i].health = 500000;
        players[i].damage = 12000;
        players[i].specialDamage = 30000;
        players[i].attackCooldown = 2;
        players[i].specialCooldown = 5;
        players[i].defense = 20;
        players[i].dodgeChance = 15;

        // Формирование имени
        std::string name = "Player_" + std::to_string(i + 1);
        copyName(players[i].name, name);
    }

    std::cout << "\nНАЧАЛО БОЯ\n" << std::endl;

    // Запуск потоков
    std::thread bayumT(bayumThread);
    std::thread playerThreads[10];

    for (int i = 0; i < playersCount; ++i) {
        playerThreads[i] = std::thread(playerThread, i);
    }

    // Ожидание завершения
    bayumT.join();
    for (int i = 0; i < playersCount; ++i) {
        playerThreads[i].join();
    }

    // Результаты
    std::cout << "\nРЕЗУЛЬТАТЫ БОЯ" << std::endl;
    if (bayum.health <= 0) {
        std::cout << "Победила команда игроков!" << std::endl;
    }
    else {
        std::cout << "Победил босс Bayum!" << std::endl;
    }

    // Топ-3 по урону
    int indices[10];
    for (int i = 0; i < playersCount; ++i) {
        indices[i] = i;
    }

    sortByDamage(indices, playersCount);

    std::cout << "\nТОП-3 ИГРОКОВ ПО УРОНУ:" << std::endl;
    for (int i = 0; i < 3 && i < playersCount; ++i) {
        int idx = indices[i];
        std::cout << (i + 1) << ". " << players[idx].name
            << " - " << playersDamage[idx] << " урона" << std::endl;
    }

    return 0;
}
#include <iostream>
#include <thread>
#include <mutex>
#include <semaphore>
#include <barrier>
#include <atomic>
#include <chrono>
#include <vector>
#include <iomanip>
#include <condition_variable>


using namespace std;

// ===================== Параметры теста =====================

// Количество операций, выполняемых каждым потоком
constexpr int ITERATIONS  = 100000;

// Количество параллельных потоков
constexpr int NUM_THREADS = 4;

// Генерирует случайную заглавную букву от 'A' до 'Z'
inline char random_char() {
    return static_cast<char>('A' + rand() % 26);
}

/* ===================== MUTEX =====================
 Mutex — блокирующий примитив синхронизации.
 Если mutex занят, поток засыпает,
 освобождая процессор.
*/

struct MutexTest {
    vector<char> buffer; // общий ресурс
    mutex mtx;           // мьютекс для защиты buffer

    void task() {
        for (int i = 0; i < ITERATIONS; ++i) {
            // Захват mutex при входе в область
            lock_guard<mutex> lock(mtx);

            // Критическая секция
            buffer.push_back(random_char());
        }
    }
};

/* ===================== SEMAPHORE =====================
 Семафор с максимальным значением 1
 работает аналогично mutex,
 но реализован через счётчик.
*/

struct SemaphoreTest {
    vector<char> buffer;                 // общий ресурс
    counting_semaphore<1> sem{1};         // бинарный семафор

    void task() {
        for (int i = 0; i < ITERATIONS; ++i) {
            sem.acquire();                // уменьшение счётчика (вход)
            buffer.push_back(random_char());
            sem.release();                // увеличение счётчика (выход)
        }
    }
};

/* ===================== SPINLOCK =====================
 SpinLock — активное ожидание.
 Поток постоянно проверяет флаг,
 не переходя в состояние сна.
*/

struct SpinLockTest {
    vector<char> buffer;                 // общий ресурс
    atomic_flag flag = ATOMIC_FLAG_INIT; // атомарный флаг

    void task() {
        for (int i = 0; i < ITERATIONS; ++i) {
            // Активное ожидание освобождения флага
            while (flag.test_and_set(memory_order_acquire)) {}

            // Критическая секция
            buffer.push_back(random_char());

            // Освобождение блокировки
            flag.clear(memory_order_release);
        }
    }
};

/* ===================== SPINWAIT =====================
 Улучшенный SpinLock.
 Поток при ожидании уступает процессор,
 уменьшая нагрузку на CPU.
*/

struct SpinWaitTest {
    vector<char> buffer;
    atomic_flag flag = ATOMIC_FLAG_INIT;

    void task() {
        for (int i = 0; i < ITERATIONS; ++i) {
            while (flag.test_and_set(memory_order_acquire)) {
                // Добровольная передача управления
                this_thread::yield();
            }

            buffer.push_back(random_char());

            flag.clear(memory_order_release);
        }
    }
};

/* ===================== MONITOR =====================
 Monitor — объект, объединяющий:
 1) данные
 2) mutex
 3) безопасные методы доступа
*/
class Monitor {
    mutex mtx;                       // мьютекс внутри объекта
    condition_variable cv;           // условная переменная
    bool locked = false;             // флаг состояния монитора
    vector<char> buffer;             // защищаемые данные

public:
    // Потокобезопасный метод "заблокировать монитор"
    void lock() {
        unique_lock<mutex> lock(mtx);
        cv.wait(lock, [this]() { return !locked; }); // ждём, пока монитор свободен
        locked = true;
    }

    // Потокобезопасный метод "разблокировать монитор"
    void unlock() { 
        unique_lock<mutex> lock(mtx);
        locked = false;
        cv.notify_one(); // сигнализируем одному ожидающему потоку
    }

    // Потокобезопасный метод добавления элемента
    void push() {
        lock();  // блокируем монитор
        buffer.push_back(random_char());
        unlock(); // разблокируем монитор
    }

    // Для демонстрации
    size_t size() {
        lock_guard<mutex> lock(mtx);
        return buffer.size();
    }
};

struct MonitorTest {
    Monitor monitor;

    void task() {
        for (int i = 0; i < ITERATIONS; ++i) {
            monitor.push(); // безопасный доступ через интерфейс
        }
    }
};

/* ===================== BARRIER =====================
 Barrier — синхронизация по фазам.
 Все потоки должны дойти до барьера,
 прежде чем продолжить выполнение.
*/

struct BarrierTest {
    vector<char> buffer;          // общий ресурс
    barrier<> sync{NUM_THREADS};  // барьер на NUM_THREADS потоков
    mutex mtx;                    // защита buffer

    void task() {
        for (int i = 0; i < ITERATIONS; ++i) {

            // Ожидание всех потоков
            sync.arrive_and_wait();

            {
                lock_guard<mutex> lock(mtx);
                buffer.push_back(random_char());
            }

            // Завершение этапа
            sync.arrive_and_wait();
        }
    }
};

/* ===================== BENCHMARK ===================== */

// Универсальная функция тестирования
template<typename Test>
void benchmark(const string& name) {
    Test test;

    // Начало измерения времени
    auto start = chrono::high_resolution_clock::now();

    vector<thread> threads;
    threads.reserve(NUM_THREADS);

    // Запуск потоков
    for (int i = 0; i < NUM_THREADS; ++i) {
        threads.emplace_back(&Test::task, &test);
    }

    // Ожидание завершения всех потоков
    for (auto& t : threads) {
        t.join();
    }

    // Конец измерения времени
    auto end = chrono::high_resolution_clock::now();

    chrono::duration<double, milli> elapsed = end - start;

    // Вывод результата
    cout << left << setw(10) << name << ": "
         << fixed << setprecision(3)
         << elapsed.count() << " ms\n";
}

/* ===================== MAIN ===================== */

int main() {
    cout << endl << "Kol-vo potokov: " << NUM_THREADS
         << ", kol-vo iteration: " << ITERATIONS << "\n\n";

    benchmark<MutexTest>("Mutex");
    benchmark<SemaphoreTest>("Semaphore");
    benchmark<MonitorTest>("Monitor");
    benchmark<SpinLockTest>("SpinLock");
    benchmark<SpinWaitTest>("SpinWait");
    benchmark<BarrierTest>("Barrier");

    return 0;
}

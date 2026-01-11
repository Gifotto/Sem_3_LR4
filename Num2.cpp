#include <iostream> 
#include <string>  
#include <vector> 
#include <unordered_map> 
#include <thread> 
#include <chrono>        // измерение времени
#include <random>        // генерация случайных чисел
#include <iomanip>       // форматированный вывод
#include <algorithm> 

using namespace std;

// ==========================
// Структура для экзамена
struct ExamResult {
    string subject;  // название предмета
    int score;       // результат экзамена (баллы)

    // Конструктор с параметрами по умолчанию
    ExamResult(const string& subj = "", int sc = 0)
        : subject(subj), score(sc) {
    }
};

// ==========================
// Структура для студента
struct Student {
    string name;                    // имя ученика
    int age;                        // возраст
    int school_id;                  // идентификатор школы
    vector<ExamResult> exam_results;// список экзаменов

    // Проверка: есть ли хотя бы один экзамен на 100 баллов
    bool hasPerfectScore() const {
        for (const auto& e : exam_results) {
            if (e.score == 100)
                return true;
        }
        return false;
    }
};

// ==========================
// Статистика по школе
struct SchoolStats {
    int student_count = 0;      // всего учеников
    int perfect_students = 0;   // учеников с хотя бы одной 100
};

// =====================================================
// Генерация случайных учеников
vector<Student> generate_students(int num_students, int num_schools) {
    vector<Student> students;

    random_device rd;   // источник энтропии
    mt19937 gen(rd());  // генератор случайных чисел

    // Возможные предметы
    vector<string> subjects = {
        "Математика", "Русский язык", "Физика", "Химия",
        "Биология", "История", "Английский язык", "Информатика"
    };

    // Возможные имена
    vector<string> names = {
        "Иван", "Мария", "Алексей", "Анна", "Дмитрий",
        "Екатерина", "Сергей", "Ольга", "Павел", "Наталья"
    };

    /*
    Uniform_int_distribution — это класс в
    библиотеке случайных чисел на C++,
    который создаёт случайные целочисленные значения
    заданного диапазона с одинаковой вероятностью.
    */
    // Распределения случайных значений
    uniform_int_distribution<> age_dist(16, 18);                 // возраст
    uniform_int_distribution<> school_dist(1, num_schools);      // номер школы
    uniform_int_distribution<> name_dist(0, names.size() - 1);   // имя
    uniform_int_distribution<> subject_dist(0, subjects.size() - 1); // предмет
    uniform_int_distribution<> score_dist(60, 100);              // баллы
    uniform_int_distribution<> exam_count_dist(1, 5);            // экзамены

    // Генерация учеников
    for (int i = 0; i < num_students; ++i) {
        Student s;

        // Имя + псевдофамилия
        s.name = names[name_dist(gen)] + " " + names[name_dist(gen)] + "ов";
        s.age = age_dist(gen);
        s.school_id = school_dist(gen);

        // Генерация экзаменов
        int num_exams = exam_count_dist(gen);
        for (int j = 0; j < num_exams; ++j) {
            string subject = subjects[subject_dist(gen)];
            int score = score_dist(gen);

            // Дополнительный шанс получить 100
            if (score_dist(gen) > 90)
                score = 100;

            s.exam_results.push_back({ subject, score });
        }

        students.push_back(s);
    }

    return students;
}

// =====================================================
// Однопоточная обработка
unordered_map<int, SchoolStats>
process_single_thread(const vector<Student>& students) {

    unordered_map<int, SchoolStats> school_stats;

    // Проход по всем ученикам
    for (const auto& s : students) {
        auto& stats = school_stats[s.school_id];

        stats.student_count++;
        if (s.hasPerfectScore())
            stats.perfect_students++;
    }

    return school_stats;
}

// =====================================================
// Обработка части массива (для одного потока)
void process_chunk(const vector<Student>& students,
    int start, int end,
    unordered_map<int, SchoolStats>& local_stats) {

    // Обрабатываем только свой диапазон
    for (int i = start; i < end; ++i) {
        const auto& s = students[i];
        auto& stats = local_stats[s.school_id];

        stats.student_count++;
        if (s.hasPerfectScore())
            stats.perfect_students++;
    }
}


int main() {
    setlocale(0, "");

    int num_students, num_threads;

    // Ввод параметров
    //cout << "Введите количество школьников (например, 100000): ";
    cout << "Enter the number of students (for example, 100,000): ";
    if (!(cin >> num_students))
        num_students = 100000;

    //cout << "Введите количество потоков для обработки: ";
    cout << "Enter the number of threads to process: ";
    if (!(cin >> num_threads))
        num_threads = 4;

    const int NUM_SCHOOLS = 100;

    // Генерация данных
    //cout << "\nГенерация данных " << num_students << " школьников..." << endl;
    cout << "\nData generation " << num_students << " schoolchildren..." << endl;
    vector<Student> students = generate_students(num_students, NUM_SCHOOLS);

    // ==========================
    // Однопоточный режим
    //cout << "\nОднопоточная обработка..." << endl;
    cout << "\nSingle-threaded processing..." << endl;

    auto start_single = chrono::high_resolution_clock::now();
    auto single_result = process_single_thread(students);
    auto end_single = chrono::high_resolution_clock::now();

    //cout << "Время выполнения: "
    cout << "Lead time: "
        << fixed << setprecision(2)
        << chrono::duration<double, milli>(end_single - start_single).count()
        << " ms" << endl;

    // ==========================
    // Многопоточный режим
    //cout << "\nМногопоточная обработка (" << num_threads << " потоков)..." << endl;
    cout << "\nMultithreaded processing (" << num_threads << " streams)..." << endl;

    auto start_multi = chrono::high_resolution_clock::now();

    vector<thread> threads;
    vector<unordered_map<int, SchoolStats>> local_stats(num_threads);

    int chunk_size = num_students / num_threads;

    // Создание потоков
    for (int i = 0; i < num_threads; ++i) {
        int start = i * chunk_size;
        int end = (i == num_threads - 1)
            ? num_students
            : (i + 1) * chunk_size;

        threads.emplace_back(
            process_chunk,
            cref(students),
            start, end,
            ref(local_stats[i])
        );
    }

    // Объединение результатов
    unordered_map<int, SchoolStats> multi_result;

    for (int i = 0; i < num_threads; ++i) {
        threads[i].join();

        for (auto it = local_stats[i].begin();
            it != local_stats[i].end(); ++it) {

            int school_id = it->first;
            const SchoolStats& stats = it->second;

            SchoolStats& global = multi_result[school_id];
            global.student_count += stats.student_count;
            global.perfect_students += stats.perfect_students;
        }
    }

    auto end_multi = chrono::high_resolution_clock::now();

    //cout << "Время выполнения: "
    cout << "Lead time: "
        << fixed << setprecision(2)
        << chrono::duration<double, milli>(end_multi - start_multi).count()
        << " ms" << endl;

    // Ускорение
    double speedup =
        chrono::duration<double, milli>(end_single - start_single).count() /
        chrono::duration<double, milli>(end_multi - start_multi).count();

    //cout << "\nУскорение: "
    cout << "\nYskorenie: "
        << fixed << setprecision(2)
        << speedup << "x" << endl;

    // ==========================
    // ТОП-3 школ
    struct SchoolRank {
        int school_id;
        int perfect_students;
        int total_students;
        double percentage;
    };

    vector<SchoolRank> rankings;

    for (auto it = multi_result.begin();
        it != multi_result.end(); ++it) {

        int school_id = it->first;
        const SchoolStats& stats = it->second;

        if (stats.student_count > 0) {
            rankings.push_back({
                school_id,
                stats.perfect_students,
                stats.student_count,
                (double)stats.perfect_students / stats.student_count * 100
                });
        }
    }

    sort(rankings.begin(), rankings.end(),
        [](const SchoolRank& a, const SchoolRank& b) {
            return a.perfect_students > b.perfect_students;
        });

    //cout << "\nТОП-3 школы по количеству школьников"
    //      << " с хотя бы одним экзаменом на 100 баллов:\n";
    
    cout << "\nTop-3 schools by the number of students"
          <<" with at least one exam for 100 points:\n";

    int top_n = min(3, (int)rankings.size());
    for (int i = 0; i < top_n; ++i) {
        const auto& r = rankings[i];
        cout << i + 1 << ". Школа № / School No" << r.school_id << ": "
            << r.perfect_students << " чел. / humans ("
            << fixed << setprecision(1)
            << r.percentage << "% из / from "
            << r.total_students << ")" << endl;
    }
}

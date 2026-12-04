#include <iostream>
#include <fstream>
#include <queue>
#include <vector>
#include <string>
#include <unordered_map>
#include <clocale>

using namespace std;

// Узел дерева Хаффмана
struct Node {
    char ch;
    int freq;
    Node* left;
    Node* right;

    Node(char c, int f) : ch(c), freq(f), left(nullptr), right(nullptr) {}
};

// Компаратор для приоритетной очереди (чтобы наверху были узлы с меньшей частотой)
struct Compare {
    bool operator()(Node* l, Node* r) {
        return l->freq > r->freq;
    }
};

// Рекурсивный обход дерева для генерации кодов
void generateCodes(Node* root, string str, unordered_map<char, string>& huffmanCode) {
    if (!root) return;

    // Если это лист, значит мы нашли символ
    if (!root->left && !root->right) {
        huffmanCode[root->ch] = str;
    }

    generateCodes(root->left, str + "0", huffmanCode);
    generateCodes(root->right, str + "1", huffmanCode);
}

// Очистка памяти
void deleteTree(Node* root) {
    if (!root) return;
    deleteTree(root->left);
    deleteTree(root->right);
    delete root;
}

// Функция сжатия файла
void encodeFile(const string& inputFile, const string& outputFile) {
    ifstream inFile(inputFile, ios::binary);
    if (!inFile) {
        cout << "Ошибка: не удалось открыть исходный файл!" << endl;
        return;
    }

    // 1. Подсчет частот
    unordered_map<char, int> freq;
    char ch;
    while (inFile.get(ch)) {
        freq[ch]++;
    }
    inFile.close();

    if (freq.empty()) {
        cout << "Файл пуст!" << endl;
        return;
    }

    // 2. Построение дерева
    priority_queue<Node*, vector<Node*>, Compare> pq;
    for (auto pair : freq) {
        pq.push(new Node(pair.first, pair.second));
    }

    while (pq.size() != 1) {
        Node* left = pq.top(); pq.pop();
        Node* right = pq.top(); pq.pop();
        Node* top = new Node('\0', left->freq + right->freq);
        top->left = left;
        top->right = right;
        pq.push(top);
    }
    Node* root = pq.top();

    // 3. Генерация кодов
    unordered_map<char, string> huffmanCode;
    generateCodes(root, "", huffmanCode);

    // 4. Запись сжатого файла
    ofstream outFile(outputFile, ios::binary);

    // Сохраняем словарь частот в начало файла (чтобы потом можно было расшифровать)
    int uniqueChars = freq.size();
    outFile.write(reinterpret_cast<char*>(&uniqueChars), sizeof(uniqueChars));
    for (auto pair : freq) {
        outFile.write(&pair.first, sizeof(char));
        outFile.write(reinterpret_cast<char*>(&pair.second), sizeof(int));
    }

    // Кодируем сам текст
    inFile.open(inputFile, ios::binary);
    string bitString = "";
    while (inFile.get(ch)) {
        bitString += huffmanCode[ch];
    }
    inFile.close();

    // Упаковка битов в байты
    char buffer = 0;
    int bitCount = 0;
    for (char bit : bitString) {
        buffer = (buffer << 1) | (bit - '0');
        bitCount++;
        if (bitCount == 8) {
            outFile.write(&buffer, sizeof(char));
            buffer = 0;
            bitCount = 0;
        }
    }
    // Записываем оставшиеся биты, если они есть
    if (bitCount > 0) {
        buffer <<= (8 - bitCount);
        outFile.write(&buffer, sizeof(char));
    }

    // Запоминаем общее количество бит, чтобы при распаковке не прочитать лишний мусор
    int totalBits = bitString.length();
    outFile.write(reinterpret_cast<char*>(&totalBits), sizeof(int));

    outFile.close();
    deleteTree(root);

    cout << "Файл успешно сжат в " << outputFile << endl;
}

// Функция декодирования (распаковки)
void decodeFile(const string& inputFile, const string& outputFile) {
    ifstream inFile(inputFile, ios::binary);
    if (!inFile) {
        cout << "Ошибка: не удалось открыть сжатый файл!" << endl;
        return;
    }

    // 1. Чтение словаря частот
    int uniqueChars;
    inFile.read(reinterpret_cast<char*>(&uniqueChars), sizeof(uniqueChars));

    unordered_map<char, int> freq;
    for (int i = 0; i < uniqueChars; i++) {
        char ch;
        int f;
        inFile.read(&ch, sizeof(char));
        inFile.read(reinterpret_cast<char*>(&f), sizeof(int));
        freq[ch] = f;
    }

    // 2. Восстановление дерева по частотам
    priority_queue<Node*, vector<Node*>, Compare> pq;
    for (auto pair : freq) {
        pq.push(new Node(pair.first, pair.second));
    }
    while (pq.size() != 1) {
        Node* left = pq.top(); pq.pop();
        Node* right = pq.top(); pq.pop();
        Node* top = new Node('\0', left->freq + right->freq);
        top->left = left;
        top->right = right;
        pq.push(top);
    }
    Node* root = pq.top();

    // 3. Чтение количества бит
    inFile.seekg(-sizeof(int), ios::end);
    int totalBits;
    inFile.read(reinterpret_cast<char*>(&totalBits), sizeof(int));

    // Возвращаемся к началу закодированного текста (пропускаем заголовок)
    int headerSize = sizeof(int) + uniqueChars * (sizeof(char) + sizeof(int));
    inFile.seekg(headerSize, ios::beg);

    // 4. Декодирование побитово
    ofstream outFile(outputFile, ios::binary);
    Node* current = root;
    char byte;
    int bitsRead = 0;

    while (inFile.get(byte) && bitsRead < totalBits) {
        for (int i = 7; i >= 0 && bitsRead < totalBits; i--) {
            int bit = (byte >> i) & 1;

            if (bit == 0) current = current->left;
            else current = current->right;

            // Если дошли до листа - записываем символ
            if (!current->left && !current->right) {
                outFile.put(current->ch);
                current = root; // Возвращаемся в корень для следующего символа
            }
            bitsRead++;
        }
    }

    inFile.close();
    outFile.close();
    deleteTree(root);

    cout << "Файл успешно восстановлен в " << outputFile << endl;
}

int main() {
    setlocale(LC_ALL, "Russian");

    int choice;
    string input, output;

    do {
        cout << "\n=== АРХИВАТОР ХАФФМАНА ===" << endl;
        cout << "1. Сжать файл" << endl;
        cout << "2. Распаковать файл" << endl;
        cout << "0. Выход" << endl;
        cout << "Выберите действие: ";
        cin >> choice;

        switch (choice) {
            case 1:
                cout << "Введите имя исходного файла: ";
                cin >> input;
                cout << "Введите имя сжатого файла (например, out.huff): ";
                cin >> output;
                encodeFile(input, output);
                break;
            case 2:
                cout << "Введите имя сжатого файла: ";
                cin >> input;
                cout << "Введите имя для восстановленного файла: ";
                cin >> output;
                decodeFile(input, output);
                break;
            case 0:
                cout << "Выход." << endl;
                break;
            default:
                cout << "Неверный пункт меню!" << endl;
        }
    } while (choice != 0);

    return 0;
}

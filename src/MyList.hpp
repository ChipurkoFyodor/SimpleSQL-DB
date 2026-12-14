#ifndef MY_LIST_HPP_SRC
#define MY_LIST_HPP_SRC

#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <utility>

// NOLINTBEGIN(cppcoreguidelines-owning-memory)

/**
 * @brief Шаблонный двусвязный кольцевой список с фиктивным узлом (sentinel).
 * @details Используется в ядре БД для хранения истории запросов и журнала транзакций (Undo).
 * @tparam T Тип элементов, хранящихся в списке.
 */
template <typename T>
class MyList {
private:
    struct Direction {
        Direction* prev = this;
        Direction* next = this;
    };

    struct MyListNode : Direction {
        T value;  // NOLINT

        explicit MyListNode(T&& val) : value(std::move(val)) {}
        explicit MyListNode(const T& val) : value(val) {}
    };

    Direction* InsertAfter(Direction* ptr, T&& value) {
        Direction* el = new MyListNode(std::move(value));
        Direction* next = ptr->next;
        next->prev = el;
        ptr->next = el;
        el->next = next;
        el->prev = ptr;
        ++size_;
        return el;
    }

    Direction* InsertAfter(Direction* ptr, const T& value) {
        Direction* el = new MyListNode(value);
        Direction* next = ptr->next;
        next->prev = el;
        ptr->next = el;
        el->next = next;
        el->prev = ptr;
        ++size_;
        return el;
    }

    void EraseNode(Direction* ptr) {
        if (ptr == &sentinel_) {
            throw std::runtime_error("Erasing sentinel node in MyList");
        }
        Direction* prev = ptr->prev;
        Direction* next = ptr->next;
        delete static_cast<MyListNode*>(ptr);
        prev->next = next;
        next->prev = prev;
        --size_;
    }

    Direction sentinel_;
    std::size_t size_{0};

public:
    class ConstIterator;

    /**
     * @brief Двунаправленный изменяемый итератор списка MyList.
     */
    class Iterator {
    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = T*;
        using reference = T&;

        Iterator() noexcept = default;
        explicit Iterator(Direction* ptr) noexcept : ptr_(ptr) {}

        Iterator& operator++() noexcept {
            ptr_ = ptr_->next;
            return *this;
        }

        Iterator operator++(int) noexcept {
            Iterator ans(*this);
            ptr_ = ptr_->next;
            return ans;
        }

        Iterator& operator--() noexcept {
            ptr_ = ptr_->prev;
            return *this;
        }

        Iterator operator--(int) noexcept {
            Iterator ans(*this);
            ptr_ = ptr_->prev;
            return ans;
        }

        [[nodiscard]] T& operator*() const noexcept {
            return static_cast<MyListNode*>(ptr_)->value;
        }

        [[nodiscard]] T* operator->() const noexcept {
            return &(static_cast<MyListNode*>(ptr_)->value);
        }

        [[nodiscard]] bool operator==(const Iterator& other) const noexcept {
            return ptr_ == other.ptr_;
        }

        [[nodiscard]] bool operator!=(const Iterator& other) const noexcept {
            return ptr_ != other.ptr_;
        }

        friend class MyList;
        friend class ConstIterator;

    private:
        Direction* ptr_ = nullptr;
    };

    /**
     * @brief Двунаправленный константный итератор списка MyList.
     */
    class ConstIterator {
    public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = const T;
        using difference_type = std::ptrdiff_t;
        using pointer = const T*;
        using reference = const T&;

        ConstIterator() noexcept = default;
        explicit ConstIterator(const Direction* ptr) noexcept : ptr_(ptr) {}
        ConstIterator(const Iterator& it) noexcept : ptr_(it.ptr_) {}  // NOLINT(google-explicit-constructor)

        ConstIterator& operator++() noexcept {
            ptr_ = ptr_->next;
            return *this;
        }

        ConstIterator operator++(int) noexcept {
            ConstIterator ans(*this);
            ptr_ = ptr_->next;
            return ans;
        }

        ConstIterator& operator--() noexcept {
            ptr_ = ptr_->prev;
            return *this;
        }

        ConstIterator operator--(int) noexcept {
            ConstIterator ans(*this);
            ptr_ = ptr_->prev;
            return ans;
        }

        [[nodiscard]] const T& operator*() const noexcept {
            return static_cast<const MyListNode*>(ptr_)->value;
        }

        [[nodiscard]] const T* operator->() const noexcept {
            return &(static_cast<const MyListNode*>(ptr_)->value);
        }

        [[nodiscard]] bool operator==(const ConstIterator& other) const noexcept {
            return ptr_ == other.ptr_;
        }

        [[nodiscard]] bool operator!=(const ConstIterator& other) const noexcept {
            return ptr_ != other.ptr_;
        }

        friend class MyList;

    private:
        const Direction* ptr_ = nullptr;
    };

    /**
     * @brief Конструктор пустого списка.
     */
    MyList() noexcept;

    /**
     * @brief Конструктор глубокого копирования.
     */
    MyList(const MyList& other);

    /**
     * @brief Конструктор перемещения.
     */
    MyList(MyList&& other) noexcept;

    /**
     * @brief Деструктор, освобождающий все узлы списка.
     */
    ~MyList() noexcept;

    MyList& operator=(const MyList& other);
    MyList& operator=(MyList&& other) noexcept;

    /**
     * @brief Полностью очищает список.
     */
    void Clear() noexcept;

    /**
     * @brief Проверяет, пуст ли список.
     * @return true, если список не содержит элементов.
     */
    [[nodiscard]] bool Empty() const noexcept;

    /**
     * @brief Возвращает текущее количество элементов в списке.
     */
    [[nodiscard]] std::size_t Size() const noexcept;

    /**
     * @brief Добавляет копию элемента в конец списка.
     */
    void PushBack(const T& value);

    /**
     * @brief Перемещает элемент в конец списка.
     */
    void PushBack(T&& value);

    /**
     * @brief Добавляет копию элемента в начало списка.
     */
    void PushFront(const T& value);

    /**
     * @brief Перемещает элемент в начало списка.
     */
    void PushFront(T&& value);

    /**
     * @brief Возвращает ссылку на первый элемент списка.
     * @throws std::out_of_range Если список пуст.
     */
    [[nodiscard]] T& Front();
    [[nodiscard]] const T& Front() const;

    /**
     * @brief Возвращает ссылку на последний элемент списка.
     * @throws std::out_of_range Если список пуст.
     */
    [[nodiscard]] T& Back();
    [[nodiscard]] const T& Back() const;

    /**
     * @brief Удаляет последний элемент списка.
     * @throws std::out_of_range Если список пуст.
     */
    void PopBack();

    /**
     * @brief Удаляет первый элемент списка.
     * @throws std::out_of_range Если список пуст.
     */
    void PopFront();

    /**
     * @brief Удаляет элемент по переданному итератору.
     * @throws std::invalid_argument Если передан итератор End().
     */
    void Erase(Iterator it);

    /**
     * @brief Удаляет первое вхождение указанного значения.
     * @param value Искомое значение.
     * @return true, если элемент был найден и удалён.
     */
    bool Remove(const T& value);

    /**
     * @brief Удаляет элемент по его порядковому индексу.
     * @param ind Индекс удаляемого элемента.
     * @throws std::out_of_range Если индекс >= Size().
     */
    void RemoveAt(std::size_t ind);

    /**
     * @brief Меняет местами два списка.
     * @param other Список, с которым меняется текущий.
     */
    void Swap(MyList<T>& other) noexcept;

    /**
     * @brief Возвращает элемент по порядковому индексу.
     * @throws std::out_of_range Если индекс >= Size().
     */
    [[nodiscard]] T& Get(std::size_t ind);
    [[nodiscard]] const T& Get(std::size_t ind) const;

    /**
     * @brief Ищет первое вхождение значения в списке.
     * @param value Искомое значение.
     * @return Итератор на найденный элемент или End(), если элемент отсутствует.
     */
    [[nodiscard]] Iterator Find(const T& value);

    /**
     * @brief Константный поиск первого вхождения значения в списке.
     * @param value Искомое значение.
     * @return Константный итератор на элемент или Cend(), если элемент отсутствует.
     */
    [[nodiscard]] ConstIterator Find(const T& value) const;

    /**
     * @brief Проверяет наличие элемента со значением value в списке.
     * @return true, если элемент найден.
     */
    [[nodiscard]] bool Contains(const T& value) const;

    [[nodiscard]] Iterator Begin() noexcept;
    [[nodiscard]] Iterator End() noexcept;
    [[nodiscard]] ConstIterator Begin() const noexcept;
    [[nodiscard]] ConstIterator End() const noexcept;
    [[nodiscard]] ConstIterator Cbegin() const noexcept;
    [[nodiscard]] ConstIterator Cend() const noexcept;

    // Совместимость со стандартным range-based for (for (const auto& x : list))
    [[nodiscard]] Iterator begin() noexcept { return Begin(); }
    [[nodiscard]] Iterator end() noexcept { return End(); }
    [[nodiscard]] ConstIterator begin() const noexcept { return Begin(); }
    [[nodiscard]] ConstIterator end() const noexcept { return End(); }
    [[nodiscard]] ConstIterator cbegin() const noexcept { return Cbegin(); }
    [[nodiscard]] ConstIterator cend() const noexcept { return Cend(); }
};

template <typename T>
MyList<T>::MyList() noexcept {
    sentinel_.next = &sentinel_;
    sentinel_.prev = &sentinel_;
}

template <typename T>
MyList<T>::MyList(const MyList& other) : MyList() {
    Direction* ptr = other.sentinel_.next;
    while (ptr != &other.sentinel_) {
        InsertAfter(sentinel_.prev, static_cast<MyListNode*>(ptr)->value);
        ptr = ptr->next;
    }
}

template <typename T>
MyList<T>::MyList(MyList&& other) noexcept : size_(other.size_) {
    if (other.Empty()) {
        sentinel_.next = &sentinel_;
        sentinel_.prev = &sentinel_;
    } else {
        sentinel_.next = other.sentinel_.next;
        sentinel_.prev = other.sentinel_.prev;
        sentinel_.next->prev = &sentinel_;
        sentinel_.prev->next = &sentinel_;
        other.sentinel_.next = other.sentinel_.prev = &other.sentinel_;
        other.size_ = 0;
    }
}

template <typename T>
MyList<T>::~MyList() noexcept {
    Clear();
}

template <typename T>
void MyList<T>::Clear() noexcept {
    Direction* ptr = sentinel_.next;
    while (ptr != &sentinel_) {
        Direction* next = ptr->next;
        delete static_cast<MyListNode*>(ptr);
        ptr = next;
    }
    sentinel_.next = &sentinel_;
    sentinel_.prev = &sentinel_;
    size_ = 0;
}

template <typename T>
MyList<T>& MyList<T>::operator=(const MyList& other) {
    if (this != &other) {
        MyList<T> temp(other);
        Swap(temp);
    }
    return *this;
}

template <typename T>
MyList<T>& MyList<T>::operator=(MyList&& other) noexcept {
    if (this != &other) {
        Clear();
        Swap(other);
    }
    return *this;
}

template <typename T>
bool MyList<T>::Empty() const noexcept {
    return size_ == 0;
}

template <typename T>
std::size_t MyList<T>::Size() const noexcept {
    return size_;
}

template <typename T>
void MyList<T>::PushBack(const T& value) {
    InsertAfter(sentinel_.prev, value);
}

template <typename T>
void MyList<T>::PushBack(T&& value) {
    InsertAfter(sentinel_.prev, std::move(value));
}

template <typename T>
void MyList<T>::PushFront(const T& value) {
    InsertAfter(&sentinel_, value);
}

template <typename T>
void MyList<T>::PushFront(T&& value) {
    InsertAfter(&sentinel_, std::move(value));
}

template <typename T>
T& MyList<T>::Front() {
    if (sentinel_.next != &sentinel_) {
        return static_cast<MyListNode*>(sentinel_.next)->value;
    }
    throw std::out_of_range("Front() of empty list");
}

template <typename T>
const T& MyList<T>::Front() const {
    if (sentinel_.next != &sentinel_) {
        return static_cast<const MyListNode*>(sentinel_.next)->value;
    }
    throw std::out_of_range("Front() of empty list");
}

template <typename T>
T& MyList<T>::Back() {
    if (sentinel_.prev != &sentinel_) {
        return static_cast<MyListNode*>(sentinel_.prev)->value;
    }
    throw std::out_of_range("Back() of empty list");
}

template <typename T>
const T& MyList<T>::Back() const {
    if (sentinel_.prev != &sentinel_) {
        return static_cast<const MyListNode*>(sentinel_.prev)->value;
    }
    throw std::out_of_range("Back() of empty list");
}

template <typename T>
void MyList<T>::PopBack() {
    if (sentinel_.prev == &sentinel_) {
        throw std::out_of_range("PopBack() of empty list");
    }
    EraseNode(sentinel_.prev);
}

template <typename T>
void MyList<T>::PopFront() {
    if (sentinel_.next == &sentinel_) {
        throw std::out_of_range("PopFront() of empty list");
    }
    EraseNode(sentinel_.next);
}

template <typename T>
void MyList<T>::Erase(Iterator it) {
    if (it.ptr_ == nullptr || it.ptr_ == &sentinel_) {
        throw std::invalid_argument("Erase from end iterator");
    }
    EraseNode(it.ptr_);
}

template <typename T>
void MyList<T>::Swap(MyList& other) noexcept {
    if (this == &other) {
        return;
    }
    const bool this_empty = (size_ == 0);
    const bool other_empty = (other.size_ == 0);
    Direction* this_first = sentinel_.next;
    Direction* this_last = sentinel_.prev;
    Direction* other_first = other.sentinel_.next;
    Direction* other_last = other.sentinel_.prev;
    if (other_empty) {
        sentinel_.next = &sentinel_;
        sentinel_.prev = &sentinel_;
    } else {
        sentinel_.next = other_first;
        sentinel_.prev = other_last;
        other_first->prev = &sentinel_;
        other_last->next = &sentinel_;
    }
    if (this_empty) {
        other.sentinel_.next = &other.sentinel_;
        other.sentinel_.prev = &other.sentinel_;
    } else {
        other.sentinel_.next = this_first;
        other.sentinel_.prev = this_last;
        this_first->prev = &other.sentinel_;
        this_last->next = &other.sentinel_;
    }
    std::swap(size_, other.size_);
}

template <typename T>
bool MyList<T>::Remove(const T& value) {
    Iterator it = Find(value);
    if (it == End()) {
        return false;
    }
    Erase(it);
    return true;
}

template <typename T>
void MyList<T>::RemoveAt(std::size_t ind) {
    if (ind >= size_) {
        throw std::out_of_range("Index is out of range");
    }
    Direction* cur = sentinel_.next;
    while (ind-- > 0) {
        cur = cur->next;
    }
    EraseNode(cur);
}

template <typename T>
T& MyList<T>::Get(std::size_t ind) {
    return const_cast<T&>(std::as_const(*this).Get(ind));
}

template <typename T>
const T& MyList<T>::Get(std::size_t ind) const {
    if (ind >= size_) {
        throw std::out_of_range("Index is out of range");
    }
    const Direction* cur = sentinel_.next;
    while (ind-- > 0) {
        cur = cur->next;
    }
    return static_cast<const MyListNode*>(cur)->value;
}

template <typename T>
typename MyList<T>::Iterator MyList<T>::Find(const T& value) {
    Direction* cur = sentinel_.next;
    while (cur != &sentinel_) {
        if (static_cast<MyListNode*>(cur)->value == value) {
            return Iterator(cur);
        }
        cur = cur->next;
    }
    return End();
}

template <typename T>
typename MyList<T>::ConstIterator MyList<T>::Find(const T& value) const {
    const Direction* cur = sentinel_.next;
    while (cur != &sentinel_) {
        if (static_cast<const MyListNode*>(cur)->value == value) {
            return ConstIterator(cur);
        }
        cur = cur->next;
    }
    return Cend();
}

template <typename T>
bool MyList<T>::Contains(const T& value) const {
    return Find(value) != Cend();
}

template <typename T>
typename MyList<T>::Iterator MyList<T>::Begin() noexcept {
    return Iterator(sentinel_.next);
}

template <typename T>
typename MyList<T>::Iterator MyList<T>::End() noexcept {
    return Iterator(&sentinel_);
}

template <typename T>
typename MyList<T>::ConstIterator MyList<T>::Begin() const noexcept {
    return ConstIterator(sentinel_.next);
}

template <typename T>
typename MyList<T>::ConstIterator MyList<T>::End() const noexcept {
    return ConstIterator(&sentinel_);
}

template <typename T>
typename MyList<T>::ConstIterator MyList<T>::Cbegin() const noexcept {
    return ConstIterator(sentinel_.next);
}

template <typename T>
typename MyList<T>::ConstIterator MyList<T>::Cend() const noexcept {
    return ConstIterator(&sentinel_);
}

// NOLINTEND(cppcoreguidelines-owning-memory)

#endif
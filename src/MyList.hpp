#ifndef MY_LIST_HPP_SRC
#define MY_LIST_HPP_SRC

#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <utility>

// NOLINTBEGIN(cppcoreguidelines-owning-memory)

template <typename T>
class MyList {
   private:
    struct Direction {
        Direction* prev = this;
        Direction* next = this;
    };

    struct MyListNode : Direction {
        T value;  // NOLINT

        explicit MyListNode(T&& val) : value(std::move(val)) {
        }

        explicit MyListNode(const T& val) : value(val) {
        }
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

    void Erase(Direction* ptr) {
        if (ptr == &sentinel_) {
            throw std::runtime_error("Erasing from empty list");
        }
        Direction* prev = ptr->prev;
        Direction* next = ptr->next;
        delete static_cast<MyListNode*>(ptr);
        prev->next = next;
        next->prev = prev;
        --size_;
    }

    Direction sentinel_;
    std::size_t size_{0UZ};

   public:
    class Iterator {
       public:
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = T*;
        using reference = T&;

        Iterator() noexcept = default;

        explicit Iterator(Direction* ptr) noexcept : ptr_(ptr) {
        }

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
            return this->ptr_ == other.ptr_;
        }

        [[nodiscard]] bool operator!=(const Iterator& other) const noexcept {
            return this->ptr_ != other.ptr_;
        }

        friend class MyList;

       private:
        Direction* ptr_ = nullptr;
    };

    MyList() noexcept;
    MyList(const MyList& other);
    MyList(MyList&& other) noexcept;
    ~MyList() noexcept;
    MyList& operator=(const MyList& other);
    MyList& operator=(MyList&& other) noexcept;
    void Clear() noexcept;
    [[nodiscard]] bool Empty() const noexcept;
    [[nodiscard]] std::size_t Size() const noexcept;
    void PushBack(const T& value);
    void PushBack(T&& value);
    void PushFront(const T& value);
    void PushFront(T&& value);
    [[nodiscard]] T& Front();
    [[nodiscard]] const T& Front() const;
    [[nodiscard]] T& Back();
    [[nodiscard]] const T& Back() const;
    void PopBack();
    void PopFront();
    void Erase(Iterator it);
    [[nodiscard]] Iterator Begin() noexcept;
    [[nodiscard]] Iterator End() noexcept;
    [[nodiscard]] T& Get(std::size_t ind);
    [[nodiscard]] const T& Get(std::size_t ind) const;
    void RemoveAt(std::size_t ind);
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
        other.size_ = 0UZ;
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
    size_ = 0UZ;
}

template <typename T>
MyList<T>& MyList<T>::operator=(const MyList& other) {
    if (this == &other) {
        return *this;
    }
    if (sentinel_.next != &sentinel_) {
        this->Clear();
    }
    Direction* ptr = other.sentinel_.next;
    while (ptr != &other.sentinel_) {
        InsertAfter(sentinel_.prev, static_cast<MyListNode*>(ptr)->value);
        ptr = ptr->next;
    }
    return *this;
}

template <typename T>
MyList<T>& MyList<T>::operator=(MyList&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    if (sentinel_.next != &sentinel_) {
        this->Clear();
    }
    size_ = other.size_;
    if (!other.Empty()) {
        sentinel_.next = other.sentinel_.next;
        sentinel_.prev = other.sentinel_.prev;
        sentinel_.next->prev = &sentinel_;
        sentinel_.prev->next = &sentinel_;
        other.sentinel_.next = &other.sentinel_;
        other.sentinel_.prev = &other.sentinel_;
        other.size_ = 0UZ;
    }
    return *this;
}

template <typename T>
bool MyList<T>::Empty() const noexcept {
    return (size_ == 0UZ);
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
        return static_cast<MyListNode*>(sentinel_.next)->value;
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
        return static_cast<MyListNode*>(sentinel_.prev)->value;
    }
    throw std::out_of_range("Back() of empty list");
}

template <typename T>
void MyList<T>::PopBack() {
    if (sentinel_.prev == &sentinel_) {
        throw std::out_of_range("PopBack() of empty list");
    }
    Erase(sentinel_.prev);
}

template <typename T>
void MyList<T>::PopFront() {
    if (sentinel_.next == &sentinel_) {
        throw std::out_of_range("PopFront() of empty list");
    }
    Erase(sentinel_.next);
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
void MyList<T>::Erase(Iterator it) {
    if (it.ptr_ == &sentinel_) {
        throw std::invalid_argument("Erase from end iterator");
    }
    Erase(it.ptr_);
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
    Direction* cur = sentinel_.next;
    while (ind-- > 0UZ) {
        cur = cur->next;
    }
    return static_cast<MyListNode*>(cur)->value;
}

template <typename T>
void MyList<T>::RemoveAt(std::size_t ind) {
    if (ind >= size_) {
        throw std::out_of_range("Index is out of range");
    }
    Direction* cur = sentinel_.next;
    while (ind-- > 0UZ) {
        cur = cur->next;
    }
    Erase(cur);
}

// NOLINTEND(cppcoreguidelines-owning-memory)

#endif
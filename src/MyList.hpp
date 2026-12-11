#pragma once

#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <utility>

// NOLINTBEGIN(cppcoreguidelines-owning-memory)

template <typename T>
class List {
   private:
    void Clear() {
        Direction* ptr = sentinel_.next;
        while (ptr != &sentinel_) {
            Direction* next = ptr->next;
            delete static_cast<ListNode*>(ptr);
            ptr = next;
        }
        sentinel_.next = &sentinel_;
        sentinel_.prev = &sentinel_;
        size_ = 0UZ;
    }

    struct Direction {
        Direction* prev = this;
        Direction* next = this;
    };

    struct ListNode : Direction {
        T value;  // NOLINT

        explicit ListNode(T&& val) : value(std::move(val)) {
        }

        explicit ListNode(const T& val) : value(val) {
        }
    };

    Direction* InsertAfter(Direction* ptr, T&& value) {
        Direction* el = new ListNode(std::move(value));
        Direction* next = ptr->next;
        next->prev = el;
        ptr->next = el;
        el->next = next;
        el->prev = ptr;
        ++size_;
        return el;
    }

    Direction* InsertAfter(Direction* ptr, const T& value) {
        Direction* el = new ListNode(value);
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
        delete static_cast<ListNode*>(ptr);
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

        Iterator() = default;

        explicit Iterator(Direction* ptr) : ptr_(ptr) {
        }

        Iterator& operator++() {
            ptr_ = ptr_->next;
            return *this;
        }

        Iterator operator++(int) {
            Iterator ans(*this);
            ptr_ = ptr_->next;
            return ans;
        }

        Iterator& operator--() {
            ptr_ = ptr_->prev;
            return *this;
        }

        Iterator operator--(int) {
            Iterator ans(*this);
            ptr_ = ptr_->prev;
            return ans;
        }

        T& operator*() const {
            return static_cast<ListNode*>(ptr_)->value;
        }

        T* operator->() const {
            return &(static_cast<ListNode*>(ptr_)->value);
        }

        bool operator==(const Iterator& other) const {
            return this->ptr_ == other.ptr_;
        }

        bool operator!=(const Iterator& other) const {
            return this->ptr_ != other.ptr_;
        }

        friend class List;

       private:
        Direction* ptr_ = nullptr;
    };

    List();
    List(const List& /*other*/);
    List(List&& /*other*/) noexcept;
    ~List();
    List& operator=(const List& /*other*/);
    List& operator=(List&& /*other*/) noexcept;
    [[nodiscard]] bool IsEmpty() const;
    [[nodiscard]] std::size_t Size() const;
    void PushBack(const T& /*value*/);
    void PushBack(T&& /*value*/);
    void PushFront(const T& /*value*/);
    void PushFront(T&& /*value*/);
    [[nodiscard]] T& Front();
    [[nodiscard]] const T& Front() const;
    [[nodiscard]] T& Back();
    [[nodiscard]] const T& Back() const;
    void PopBack();
    void PopFront();
    void Erase(Iterator /*it*/);
    Iterator Begin();
    Iterator End();
};

template <typename T>
List<T>::List() {
    sentinel_.next = &sentinel_;
    sentinel_.prev = &sentinel_;
}

template <typename T>
List<T>::List(const List& other) : List() {
    Direction* ptr = other.sentinel_.next;
    while (ptr != &other.sentinel_) {
        InsertAfter(sentinel_.prev, static_cast<ListNode*>(ptr)->value);
        ptr = ptr->next;
    }
}

template <typename T>
List<T>::List(List&& other) noexcept : size_(other.size_) {
    if (other.IsEmpty()) {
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
List<T>::~List() {
    Clear();
}

template <typename T>
List<T>& List<T>::operator=(const List<T>& other) {
    if (this == &other) {
        return *this;
    }
    if (sentinel_.next != &sentinel_) {
        this->Clear();
    }
    Direction* ptr = other.sentinel_.next;
    while (ptr != &other.sentinel_) {
        InsertAfter(sentinel_.prev, static_cast<ListNode*>(ptr)->value);
        ptr = ptr->next;
    }
    return *this;
}

template <typename T>
List<T>& List<T>::operator=(List<T>&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    if (sentinel_.next != &sentinel_) {
        this->Clear();
    }
    size_ = other.size_;
    if (!other.IsEmpty()) {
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
bool List<T>::IsEmpty() const {
    return (size_ == 0UZ);
}

template <typename T>
std::size_t List<T>::Size() const {
    return size_;
}

template <typename T>
void List<T>::PushBack(const T& value) {
    InsertAfter(sentinel_.prev, value);
}

template <typename T>
void List<T>::PushBack(T&& value) {
    InsertAfter(sentinel_.prev, std::move(value));
}

template <typename T>
void List<T>::PushFront(const T& value) {
    InsertAfter(&sentinel_, value);
}

template <typename T>
void List<T>::PushFront(T&& value) {
    InsertAfter(&sentinel_, std::move(value));
}

template <typename T>
T& List<T>::Front() {
    if (sentinel_.next != &sentinel_) {
        return static_cast<ListNode*>(sentinel_.next)->value;
    }
    throw std::out_of_range("Front() of empty list");
}

template <typename T>
const T& List<T>::Front() const {
    if (sentinel_.next != &sentinel_) {
        return static_cast<ListNode*>(sentinel_.next)->value;
    }
    throw std::out_of_range("Front() of empty list");
}

template <typename T>
T& List<T>::Back() {
    if (sentinel_.prev != &sentinel_) {
        return static_cast<ListNode*>(sentinel_.prev)->value;
    }
    throw std::out_of_range("Back() of empty list");
}

template <typename T>
const T& List<T>::Back() const {
    if (sentinel_.prev != &sentinel_) {
        return static_cast<ListNode*>(sentinel_.prev)->value;
    }
    throw std::out_of_range("Back() of empty list");
}

template <typename T>
void List<T>::PopBack() {
    if (sentinel_.prev == &sentinel_) {
        throw std::out_of_range("PopBack() of empty list");
    }
    Erase(sentinel_.prev);
}

template <typename T>
void List<T>::PopFront() {
    if (sentinel_.next == &sentinel_) {
        throw std::out_of_range("PopFront() of empty list");
    }
    Erase(sentinel_.next);
}

template <typename T>
List<T>::Iterator List<T>::Begin() {
    return Iterator(sentinel_.next);
}

template <typename T>
List<T>::Iterator List<T>::End() {
    return Iterator(&sentinel_);
}

template <typename T>
void List<T>::Erase(Iterator it) {
    if (it.ptr_ == &sentinel_) {
        throw std::invalid_argument("Erase from end iterator");
    }
    Erase(it.ptr_);
}

template <typename T>
typename List<T>::Iterator begin(List<T>& a) {
    return a.Begin();
}

template <typename T>
typename List<T>::Iterator end(List<T>& a) {
    return a.End();
}

// NOLINTEND(cppcoreguidelines-owning-memory)
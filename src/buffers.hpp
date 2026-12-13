#pragma once

#include <cstddef>
#include<algorithm>
#include<new>
#include <cstdlib>
#include <cstring>
#include <limits>

// Assignment 2, Part A: a dynamically growing FIFO byte queue.
class ByteQueue {
private:
    unsigned char* data_ = nullptr;
    size_t size_ = 0;
    size_t capacity_ = 0;

public:
    ByteQueue() = default;

    ~ByteQueue() {
        std::free(data_);
    }

    // This beginner version owns its memory, so don't copy it accidentally.
    ByteQueue(const ByteQueue&) = delete;
    ByteQueue& operator=(const ByteQueue&) = delete;

    size_t size() const {
        return size_;
    }

    const unsigned char* data() const {
        return data_;
    }

    bool append(const void* source, size_t count) {
        if (count == 0) {
            return true;
        }

        if (count > std::numeric_limits<size_t>::max() - size_) {
            return false;  // Prevent size arithmetic from overflowing.
        }

        const size_t required = size_ + count;

        if (required > capacity_) {
            size_t new_capacity = capacity_ == 0 ? 64 : capacity_;

            while (new_capacity < required) {
                if (new_capacity > std::numeric_limits<size_t>::max() / 2) {
                    new_capacity = required;
                    break;
                }
                new_capacity *= 2;
            }

            void* new_memory = std::realloc(data_, new_capacity);
            if (new_memory == nullptr) {
                return false;  // Keep the old queue unchanged on allocation failure.
            }

            data_ = static_cast<unsigned char*>(new_memory);
            capacity_ = new_capacity;
        }

        std::memcpy(data_ + size_, source, count);
        size_ += count;
        return true;
    }

    // Copy bytes out without removing them.
    bool peek(size_t offset, void* destination, size_t count) const {
        if (offset > size_ || count > size_ - offset) {
            return false;  // Requested bytes are not all in the queue.
        }

        if (count > 0) {
            std::memcpy(destination, data_ + offset, count);
        }
        return true;
    }

    bool consume(size_t count) {
        if (count > size_) {
            return false;  // Cannot remove more bytes than are stored.
        }

        // This is O(n): all remaining bytes have to move toward the front.
        if (count < size_) {
            std::memmove(data_, data_ + count, size_ - count);
        }

        size_ -= count;
        return true;
    }
};


// Fixed-capacity circular FIFO byte buffer.
class RingBuffer {
private:
    unsigned char* data_ = nullptr;
    size_t capacity_ = 0;
    size_t head_ = 0;
    size_t size_ = 0;

public:
    explicit RingBuffer(size_t requested_capacity) {
        if (requested_capacity > 0) {
            data_ = new (std::nothrow) unsigned char[requested_capacity];
            if (data_ != nullptr) {
                capacity_ = requested_capacity;
            }
        }
    }

    ~RingBuffer() {
        delete[] data_;
    }

    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    size_t size() const {
        return size_;
    }

    size_t capacity() const {
        return capacity_;
    }

    size_t free_space() const {
        return capacity_ - size_;
    }

    bool append(const void* source, size_t count) {
        if (count > free_space()) return false;
        if (count == 0) return true;

        const auto* input =
            static_cast<const unsigned char*>(source);

        const size_t tail = (head_ + size_) % capacity_;
        const size_t first_part =
            std::min(count, capacity_ - tail);

        std::memcpy(data_ + tail, input, first_part);

        if (count > first_part) {
            std::memcpy(data_, input + first_part, count - first_part);
        }

        size_ += count;
        return true;
    }

    bool peek(size_t offset, void* destination, size_t count) const {
        if (offset > size_ || count > size_ - offset) return false;
        if (count == 0) return true;

        auto* output = static_cast<unsigned char*>(destination);
        const size_t start = (head_ + offset) % capacity_;
        const size_t first_part =
            std::min(count, capacity_ - start);

        std::memcpy(output, data_ + start, first_part);

        if (count > first_part) {
            std::memcpy(output + first_part, data_, count - first_part);
        }

        return true;
    }

    bool consume(size_t count) {
        if (count > size_) return false;

        if (capacity_ > 0) {
            head_ = (head_ + count) % capacity_;
        }

        size_ -= count;
        return true;
    }
};

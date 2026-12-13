#include "buffers.hpp"

#include <cassert>
#include <cstring>
#include <iostream>

int main() {
    // Check the dynamic queue.
    ByteQueue queue;
    assert(queue.size() == 0);
    assert(queue.append("abc", 3));
    assert(queue.size() == 3);

    char queue_output[8]{};
    assert(queue.peek(0, queue_output, 3));
    assert(std::memcmp(queue_output, "abc", 3) == 0);

    assert(queue.consume(1));
    assert(queue.size() == 2);
    assert(queue.peek(0, queue_output, 2));
    assert(std::memcmp(queue_output, "bc", 2) == 0);

    // Check ring buffer full, empty, wrapping, peek, and overflow.
    RingBuffer ring(8);
    assert(ring.capacity() == 8);
    assert(ring.size() == 0);

    assert(ring.append("abcdef", 6));
    assert(!ring.append("xyz", 3)); // Only two spaces remain.
    assert(ring.consume(5));

    // The data wraps around the end of the underlying array.
    assert(ring.append("ghijkl", 6));

    char ring_output[16]{};
    assert(ring.size() == 7);
    assert(ring.peek(0, ring_output, 7));
    assert(std::memcmp(ring_output, "fghijkl", 7) == 0);

    // The four bytes being peeked cross the end of the array.
    char wrapped_header[5]{};
    assert(ring.peek(1, wrapped_header, 4));
    assert(std::memcmp(wrapped_header, "ghij", 4) == 0);

    assert(!ring.consume(8));
    assert(ring.consume(7));
    assert(ring.size() == 0);

    assert(ring.append("12345678", 8)); // Exactly full.
    assert(!ring.append("!", 1));       // No room left.
    assert(ring.consume(8));            // Empty again.
    assert(ring.size() == 0);

    std::cout << "buffer checks passed\n";
    return 0;
}

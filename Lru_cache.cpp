#include <iostream>
#include <unordered_map>
#include <mutex>
#include <stdexcept>

// --- 1. DLinkedListNode Class (Data Abstraction) ---
// Represents an entry in the cache (Doubly Linked List Node)
template <typename K, typename V>
class DLinkedListNode
{
public:
    K key;
    V value;
    DLinkedListNode<K, V> *prev;
    DLinkedListNode<K, V> *next;

    DLinkedListNode(const K &k, const V &v) : key(k), value(v), prev(nullptr), next(nullptr) {}
};

// --- 2. DLinkedList Class (List Management Abstraction) ---
// Manages the order of nodes for LRU policy
template <typename K, typename V>
class DLinkedList
{
private:
    DLinkedListNode<K, V> *head;
    DLinkedListNode<K, V> *tail;
    int size;

public:
    DLinkedList() : head(nullptr), tail(nullptr), size(0) {}
    ~DLinkedList()
    {
        DLinkedListNode<K, V> *current = head;
        while (current)
        {
            DLinkedListNode<K, V> *next = current->next;
            delete current;
            current = next;
        }
    }

    // Add a new node to the front (Most Recently Used)
    void add_front(DLinkedListNode<K, V> *node)
    {
        if (!head)
        {
            head = tail = node;
        }
        else
        {
            node->next = head;
            head->prev = node;
            head = node;
        }
        size++;
    }

    // Move an existing node to the front
    void move_to_front(DLinkedListNode<K, V> *node)
    {
        if (node == head)
            return; // Already MRU

        // Unlink the node
        if (node->prev)
            node->prev->next = node->next;
        if (node->next)
            node->next->prev = node->prev;

        // Update tail if the node was the tail
        if (node == tail)
        {
            tail = node->prev;
        }

        node->prev = nullptr;
        add_front(node); // Relink to front
        size--;          // add_front increments it back
    }

    // Remove the tail node (Least Recently Used)
    DLinkedListNode<K, V> *remove_tail()
    {
        if (!tail)
            return nullptr;

        DLinkedListNode<K, V> *removed_node = tail;
        tail = tail->prev;

        if (tail)
        {
            tail->next = nullptr;
        }
        else
        {
            head = nullptr; // List is now empty
        }
        removed_node->prev = nullptr;
        removed_node->next = nullptr;

        size--;
        return removed_node;
    }
};

// --- 3. LRUCache Class (Composition & Thread Safety) ---
// The main class using the list (recency) and map (lookup)
template <typename K, typename V>
class LRUCache
{
private:
    int capacity;
    DLinkedList<K, V> cache_list;
    // Maps the key to the corresponding node in the list for O(1) access
    std::unordered_map<K, DLinkedListNode<K, V> *> cache_map;
    std::mutex mtx; // Mutex for thread-safe access

public:
    LRUCache(int cap) : capacity(cap)
    {
        if (cap <= 0)
            throw std::invalid_argument("Capacity must be positive.");
    }

    // Retrieve value. O(1) complexity.
    V get(const K &key)
    {
        std::lock_guard<std::mutex> lock(mtx); // Acquire lock for thread safety

        if (cache_map.find(key) == cache_map.end())
        {
            // Key not found
            // Throw exception or return a default/optional value depending on requirements
            throw std::out_of_range("Key not found in cache.");
        }

        DLinkedListNode<K, V> *node = cache_map[key];
        cache_list.move_to_front(node); // Mark as Most Recently Used
        return node->value;
    }

    // Insert or update value. O(1) complexity.
    void put(const K &key, const V &value)
    {
        std::lock_guard<std::mutex> lock(mtx); // Acquire lock for thread safety

        if (cache_map.count(key))
        {
            // Key exists: Update value and move to front
            DLinkedListNode<K, V> *node = cache_map[key];
            node->value = value;
            cache_list.move_to_front(node);
        }
        else
        {
            // New key: Create new node
            DLinkedListNode<K, V> *new_node = new DLinkedListNode<K, V>(key, value);
            cache_list.add_front(new_node);
            cache_map[key] = new_node;

            // Check capacity limit
            if (cache_map.size() > capacity)
            {
                // Remove Least Recently Used (tail)
                DLinkedListNode<K, V> *lru_node = cache_list.remove_tail();
                if (lru_node)
                {
                    cache_map.erase(lru_node->key);
                    delete lru_node;
                }
            }
        }
    }
};

// --- Main function for testing and demonstration ---
int main()
{
    try
    {
        LRUCache<int, std::string> cache(3); // Capacity of 3

        std::cout << "Putting (1, A), (2, B), (3, C)\n";
        cache.put(1, "A"); // 1 is MRU
        cache.put(2, "B"); // 2 is MRU
        cache.put(3, "C"); // 3 is MRU. Cache: [3, 2, 1]

        std::cout << "GET 2: " << cache.get(2) << "\n"; // 2 becomes MRU. Cache: [2, 3, 1]

        std::cout << "Putting (4, D) - Should evict 1 (LRU)\n";
        cache.put(4, "D"); // Cache: [4, 2, 3] (1 is evicted)

        try
        {
            std::cout << "GET 1: ";
            cache.get(1); // Throws exception
        }
        catch (const std::out_of_range &e)
        {
            std::cout << "Error: " << e.what() << " (Expected)\n";
        }

        std::cout << "GET 3: " << cache.get(3) << "\n"; // 3 becomes MRU. Cache: [3, 4, 2]

        // Demonstrate update: Update 4's value and move it to MRU
        std::cout << "Putting (4, D_Updated) - Update value\n";
        cache.put(4, "D_Updated"); // 4 becomes MRU. Cache: [4, 3, 2]
        std::cout << "GET 4: " << cache.get(4) << "\n";
    }
    catch (const std::exception &e)
    {
        std::cerr << "Caught exception: " << e.what() << "\n";
    }

    return 0;
}
#pragma once
#include <string>
#include "product.h"

struct Movement {
    std::string id;          
    std::string productId;
    std::string type;       
    std::string reason;     
    int qty;
    std::string date;
    Movement* next;
    Movement* prev;
};

class StockManager {
private:
    ProductManager* pm;     
    Movement* head;
    Movement* tail;
    int nextNo;

    void clearList();
    void appendMovement(Movement* m);    
    bool applyMovement(const std::string& productId, const std::string& type,
                       int qty, const std::string& reason, std::string& err);

public:
    StockManager(ProductManager* productManager);
    ~StockManager();
    bool stockIn(const std::string& productId, int qty, const std::string& reason,
                 std::string& err);
    bool stockOut(const std::string& productId, int qty, const std::string& reason,
                  std::string& err);
    int getHistory(const std::string& productId, Movement* results[], int maxResults);

    Movement* getHead();     
    Movement* getTail();   

    bool save(const std::string& fileName = "movements.txt");
    void load(const std::string& fileName = "movements.txt");
};
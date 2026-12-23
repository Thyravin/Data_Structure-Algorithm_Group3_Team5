#pragma once
// Stock Hub - Function 3: Product Management
// Products are stored in a Singly Linked List (SLL).

#include <string>

class StockManager;   // defined in stock_movement.h

// One node of the SLL = one product
struct Product {
    std::string id;          // P001
    std::string name;
    std::string size;        // XS, S, M, L, XL, XXL, Free Size
    std::string supplierId;  // S001
    double price;
    int quantity;            // current stock (only StockManager changes it)
    Product* next;
};

// Helper functions (used by both product and stock files)
std::string makeId(char prefix, int no);       // makeId('P', 1) -> "P001"
std::string toLower(std::string s);
bool isValidText(const std::string& s);        // not empty, no '|'
std::string getCurrentDate();                  // "2026-12-02 07:56"

bool supplierIdExists(const std::string& id);
bool clientIdExists(const std::string& id);

class ProductManager {
private:
    Product* head;
    Product* tail;
    int nextNo;                // number for the next product ID

    void clearList();          // delete every node

public:
    ProductManager();
    ~ProductManager();

    // TODO: Supplier / Client teammates replace these with real checks.
    bool supplierExists(const std::string& supplierId);
    bool clientExists(const std::string& clientId);

    // Add a product linked to a supplier. Returns the new ID, or "" and sets err.
    std::string addProduct(const std::string& name, const std::string& size,
                           const std::string& supplierId, double price, std::string& err);

    Product* findProduct(const std::string& id);   // NULL if not found
    Product* getHead();                            // to view all products

    // Search by ID, name, size, or supplier ID. Fills results[], returns how many found.
    int searchProducts(const std::string& keyword, Product* results[], int maxResults);

    // Sell to a client: stock out with reason "Sale". total = price * qty.
    bool sellProduct(StockManager* stock, const std::string& productId,
                     const std::string& clientId, int qty,
                     double& total, std::string& err);

    // Restock from supplier: stock in with reason "Purchase". cost = price * qty.
    bool restockProduct(StockManager* stock, const std::string& productId,
                        int qty, double& cost, std::string& err);

    // Update product details (name, size, supplier, price). Quantity is managed by StockManager.
    bool updateProduct(const std::string& productId, const std::string& name,
                       const std::string& size, const std::string& supplierId,
                       double price, std::string& err);

    // GUI must show the confirmation dialog BEFORE calling this.
    bool deleteProduct(const std::string& productId, std::string& err);

    bool save(const std::string& fileName = "products.txt");
    void load(const std::string& fileName = "products.txt");
};
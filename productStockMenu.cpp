#include "productStockMenu.h"

#include <iostream>
#include <iomanip>
#include <cstdlib>
using namespace std;

static string inputText(const string& prompt) {
    string s;
    cout << prompt;
    if (!getline(cin >> ws, s)) {          
        cout << "\nInput closed. Goodbye!" << endl;
        exit(0);
    }
    return s;
}

static int inputInt(const string& prompt) {
    string s = inputText(prompt);
    for (size_t i = 0; i < s.length(); i++) {
        if (s[i] < '0' || s[i] > '9') return -1;
    }
    return atoi(s.c_str());
}

static double inputDouble(const string& prompt) {
    return atof(inputText(prompt).c_str());
}

static void printProductHeader() {
    cout << left << setw(8) << "ID" << setw(22) << "Name" << setw(11) << "Size"
         << setw(10) << "Supplier" << setw(10) << "Price" << "Stock" << endl;
    cout << "---------------------------------------------------------------------" << endl;
}

static void printProduct(Product* p) {
    cout << left << setw(8) << p->id << setw(22) << p->name << setw(11) << p->size
         << setw(10) << p->supplierId << setw(10) << p->price << p->quantity << endl;
}

static void printMovementHeader() {
    cout << left << setw(8) << "ID" << setw(9) << "Product" << setw(6) << "Type"
         << setw(6) << "Qty" << setw(15) << "Reason" << "Date" << endl;
    cout << "------------------------------------------------------------" << endl;
}

static void printMovement(Movement* m) {
    cout << left << setw(8) << m->id << setw(9) << m->productId << setw(6) << m->type
         << setw(6) << m->qty << setw(15) << m->reason << m->date << endl;
}

static void addProduct(ProductManager& pm) {
    string name = inputText("Product name: ");
    string size = inputText("Size (XS/S/M/L/XL/XXL/Free Size): ");
    string supplierId = inputText("Supplier ID: ");
    double price = inputDouble("Price: ");
    string err;
    string id = pm.addProduct(name, size, supplierId, price, err);
    if (id == "") cout << "Error: " << err << endl;
    else cout << "Product added. ID = " << id << endl;
}

static void viewProducts(ProductManager& pm) {
    Product* cur = pm.getHead();
    if (cur == NULL) {
        cout << "No products yet." << endl;
        return;
    }
    printProductHeader();
    while (cur != NULL) {
        printProduct(cur);
        cur = cur->next;
    }
}

static void searchProducts(ProductManager& pm) {
    string keyword = inputText("Search (ID, name, size or supplier): ");
    Product* found[100];
    int n = pm.searchProducts(keyword, found, 100);
    if (n == 0) {
        cout << "No product found." << endl;
        return;
    }
    printProductHeader();
    for (int i = 0; i < n; i++) printProduct(found[i]);
}

static void sellProduct(ProductManager& pm, StockManager& sm) {
    string productId = inputText("Product ID: ");
    string clientId = inputText("Client ID: ");
    int qty = inputInt("Quantity: ");
    double total = 0;
    string err;
    if (pm.sellProduct(&sm, productId, clientId, qty, total, err))
        cout << "Sold. Total = " << total << endl;
    else
        cout << "Error: " << err << endl;
}

static void restockProduct(ProductManager& pm, StockManager& sm) {
    string productId = inputText("Product ID: ");
    int qty = inputInt("Quantity: ");
    double cost = 0;
    string err;
    if (pm.restockProduct(&sm, productId, qty, cost, err))
        cout << "Restocked. Cost = " << cost << endl;
    else
        cout << "Error: " << err << endl;
}

static void editProduct(ProductManager& pm) {
    string productId = inputText("Product ID to edit: ");
    Product* p = pm.findProduct(productId);
    if (p == NULL) {
        cout << "Error: Product not found." << endl;
        return;
    }
    cout << "Editing " << p->id << " (" << p->name << ", size " << p->size
         << ", supplier " << p->supplierId << ", price " << p->price << ")" << endl;
    string name = inputText("New product name: ");
    string size = inputText("New size (XS/S/M/L/XL/XXL/Free Size): ");
    string supplierId = inputText("New supplier ID: ");
    double price = inputDouble("New price: ");
    string err;
    if (pm.updateProduct(productId, name, size, supplierId, price, err))
        cout << "Product updated." << endl;
    else
        cout << "Error: " << err << endl;
}

static void deleteProduct(ProductManager& pm) {
    string productId = inputText("Product ID to delete: ");
    Product* p = pm.findProduct(productId);
    if (p == NULL) {
        cout << "Error: Product not found." << endl;
        return;
    }
    string answer = inputText("Delete " + p->name + "? (y/n): ");  
    if (answer != "y" && answer != "Y") {
        cout << "Cancelled." << endl;
        return;
    }
    string err;
    if (pm.deleteProduct(productId, err)) cout << "Product deleted." << endl;
    else cout << "Error: " << err << endl;
}

static void stockIn(StockManager& sm) {
    string productId = inputText("Product ID: ");
    int qty = inputInt("Quantity: ");
    cout << "Reason: 1. Purchase  2. Return  3. Adjustment" << endl;
    int choice = inputInt("Choose: ");
    string reason;
    if (choice == 1) reason = "Purchase";
    else if (choice == 2) reason = "Return";
    else if (choice == 3) reason = "Adjustment";
    else {
        cout << "Error: Invalid reason." << endl;
        return;
    }
    string err;
    if (sm.stockIn(productId, qty, reason, err)) cout << "Stock in recorded." << endl;
    else cout << "Error: " << err << endl;
}

static void stockOut(StockManager& sm) {
    string productId = inputText("Product ID: ");
    int qty = inputInt("Quantity: ");
    cout << "Reason: 1. Sale  2. Damaged/Lost  3. Adjustment" << endl;
    int choice = inputInt("Choose: ");
    string reason;
    if (choice == 1) reason = "Sale";
    else if (choice == 2) reason = "Damaged/Lost";
    else if (choice == 3) reason = "Adjustment";
    else {
        cout << "Error: Invalid reason." << endl;
        return;
    }
    string err;
    if (sm.stockOut(productId, qty, reason, err)) cout << "Stock out recorded." << endl;
    else cout << "Error: " << err << endl;
}

static void showHistory(StockManager& sm, const string& productId) {
    Movement* hist[500];
    int n = sm.getHistory(productId, hist, 500);      
    if (n == 0) {
        cout << "No movements yet." << endl;
        return;
    }
    printMovementHeader();
    for (int i = 0; i < n; i++) printMovement(hist[i]);
}

void productMenu(ProductManager& pm, StockManager& sm) {
    int choice = -1;
    while (choice != 0) {
        cout << "\n===== PRODUCT MANAGEMENT =====" << endl;
        cout << "1. Add product" << endl;
        cout << "2. View all products" << endl;
        cout << "3. Search products" << endl;
        cout << "4. Sell product" << endl;
        cout << "5. Restock product" << endl;
        cout << "6. Edit product" << endl;
        cout << "7. Delete product" << endl;
        cout << "0. Back" << endl;
        choice = inputInt("Choose: ");

        if (choice == 1) addProduct(pm);
        else if (choice == 2) viewProducts(pm);
        else if (choice == 3) searchProducts(pm);
        else if (choice == 4) sellProduct(pm, sm);
        else if (choice == 5) restockProduct(pm, sm);
        else if (choice == 6) editProduct(pm);
        else if (choice == 7) deleteProduct(pm);
        else if (choice != 0) cout << "Invalid choice." << endl;
    }
}

void stockMenu(StockManager& sm) {
    int choice = -1;
    while (choice != 0) {
        cout << "\n===== STOCK IN & OUT =====" << endl;
        cout << "1. Stock in" << endl;
        cout << "2. Stock out" << endl;
        cout << "3. Movement history (all)" << endl;
        cout << "4. Movement history (one product)" << endl;
        cout << "0. Back" << endl;
        choice = inputInt("Choose: ");

        if (choice == 1) stockIn(sm);
        else if (choice == 2) stockOut(sm);
        else if (choice == 3) showHistory(sm, "");
        else if (choice == 4) showHistory(sm, inputText("Product ID: "));
        else if (choice != 0) cout << "Invalid choice." << endl;
    }
}
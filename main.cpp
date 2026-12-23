// =====================================================================
//  ONLINE METRO BUS SEAT RESERVATION SYSTEM
//  Programming Fundamentals Lab (CS111L) - Semester Project
//  Language: C++   |   GUI: SFML 2.6.2   |   IDE: Visual Studio 2022 (x64)
//
//  Rule of the project: NO classes. Only structures, arrays and functions.
//
//  Sections of this file:
//   1. Constants, enums and colours
//   2. Structures
//   3. Global data
//   4. Small helper functions (strings, validation, recursion)
//   5. File handling (create, load, save)
//   6. Program logic (register, login, booking, cancel, admin)
//   7. Drawing helpers (gradients, 3D panels, buttons, text boxes)
//   8. Bus illustration
//   9. Screens (one function for every screen, 13 screens)
//  10. Main loop (events, screen change, main)
// =====================================================================
#define _CRT_SECURE_NO_WARNINGS          // lets Visual Studio use localtime()
#include <SFML/Graphics.hpp>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <cmath>
using namespace std;

// =====================================================================
// 1. CONSTANTS, ENUMS AND COLOURS
// =====================================================================
const int ROWS = 10, COLS = 4, SEATS_PER_BUS = 40;   // 10 x 4 seat layout
const int MAX_ROUTES = 8, MAX_USERS = 200, MAX_BOOKINGS = 1000;
const int MAX_SELECT = 4;                 // BR1: 1 to 4 seats per booking
const int RESERVED_ROWS = 2;              // BR5: rows 1 and 2 for women and children
const double STUDENT_DISCOUNT = 0.20;     // BR4: 20% discount for students
const double REFUND_RATE = 0.80;          // BR6: 80% refund on cancellation
const float VIEW_W = 1600, VIEW_H = 900;  // design size of every screen
const float PI = 3.14159f;
const string ADMIN_USERNAME = "admin", ADMIN_PASSWORD = "admin123";

// All screens of the program. One variable tells the main loop what to draw.
enum Screen {
    MAIN, REGISTER, LOGIN, ADMIN_LOGIN, PASSENGER_HOME, ROUTES,
    SEATMAP, CONFIRM, TICKET, CANCEL, ADMIN_HOME, REPORT, USERS
};
enum PassengerType { GENERAL, WOMAN, CHILD };
enum ButtonStyle { STYLE_ORANGE, STYLE_RED, STYLE_PURPLE, STYLE_DARK };

// Colour theme: deep red, purple, maroon and orange on dark backgrounds
const sf::Color BG_TOP(24, 8, 32), BG_BOTTOM(46, 8, 22);
const sf::Color PANEL_TOP(56, 24, 66), PANEL_BOTTOM(34, 13, 42);
const sf::Color MAROON(112, 20, 44), DEEP_RED(178, 26, 50);
const sf::Color PURPLE(118, 50, 176), DARK_PURPLE(60, 22, 90);
const sf::Color ORANGE(246, 132, 34), LIGHT_ORANGE(255, 188, 96);
const sf::Color TEXT_COLOR(250, 242, 248), MUTED(192, 166, 198);
const sf::Color SEAT_GREEN(36, 170, 94), SEAT_RED(208, 40, 56), SEAT_YELLOW(250, 206, 44);
const sf::Color SHADOW(0, 0, 0, 110), GLASS_TOP(100, 88, 156), GLASS_BOTTOM(30, 22, 62);

// =====================================================================
// 2. STRUCTURES (data only, no member functions)
// =====================================================================
struct Route {
    int id;
    string from, to, time, busNo;
    int seats, fare;
};

struct Passenger {
    int id;
    string name, username, password;   // password is saved in coded form
    bool student;                      // BR4: true = student (20% discount)
};

struct Booking {
    int ticketNo, passengerId, routeId;
    string seatLabels;                 // for example "B3;B4"
    int seatCount;
    double total;
    string status, date, fareType;     // "Active"/"Cancelled", date, "Student"/"Regular"
};

// One GUI button: the same data is used to draw it and to test a click
struct Button {
    float x, y, w, h;
    string label;
    bool enabled;
};

// =====================================================================
// 3. GLOBAL DATA
// =====================================================================
Route routes[MAX_ROUTES];            int routeCount = 0;
Passenger users[MAX_USERS];          int userCount = 0;
Booking* bookings = nullptr;         int bookingCount = 0;  // dynamic array (new/delete)
char seat[MAX_ROUTES][ROWS][COLS];   // 'O' = open (free), 'X' = booked
int nextTicketNo = 5001;

// SFML objects
sf::RenderWindow window;
sf::RenderTarget* target = &window;  // pointer: where the drawing helpers draw
sf::Font font;
sf::RenderTexture* busTexture = nullptr;  // bus picture (created with new, freed with delete)

// Screen state
Screen screen = MAIN, nextScreen = MAIN;
int fadeAlpha = 255;                 // for the fade-in screen transition
int frameCounter = 0;

// Session data
int currentUser = -1;                // index in users[]
int currentRoute = -1;               // index in routes[]
int currentTicket = -1;              // index in bookings[]
int selRow[MAX_SELECT], selCol[MAX_SELECT], selCount = 0;  // selected seats
PassengerType passengerType = GENERAL;
bool isStudent = false;             // copied from the logged-in passenger's account
bool regStudent = false;            // Student Yes/No choice on the register screen
int nextPassengerId = 101;          // never reused, even after an account is deleted
int userPage = 0;                   // page number on the admin Passengers screen
int pendingDelete = -1;             // user index waiting for "Confirm" (two-click delete)
int adminSelectedRoute = -1;
int lastCancelled = -1;

// Text boxes, messages and mouse
string field[5];                     // text typed in the text boxes of a screen
int focus = 0, boxCount = 0, lastBoxCount = 0;
string message = "";
bool messageOk = true;
int messageTimer = 0;
bool clicked = false, enterPressed = false;
float clickX = 0, clickY = 0, mouseX = 0, mouseY = 0;

// =====================================================================
// 4. SMALL HELPER FUNCTIONS
// =====================================================================

// Shows a message in the window. ok = true (success) or false (error).
void showMessage(string text, bool ok) {
    message = text;
    messageOk = ok;
    messageTimer = 260;              // about 4 seconds at 60 frames per second
}

// Formats money, for example 48 -> "Rs 48" and 38.4 -> "Rs 38.40"
string money(double value) {
    ostringstream out;
    out << fixed << setprecision(2) << value;
    string s = out.str();
    if (s.size() > 3 && s.substr(s.size() - 3) == ".00")
        s = s.substr(0, s.size() - 3);
    return "Rs " + s;
}

// Returns true if the text has only digits (and is not empty)
bool isNumber(string s) {
    if (s.empty()) return false;
    for (int i = 0; i < (int)s.size(); i++)
        if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

// Returns true if the text contains a space
bool hasSpace(string s) {
    return s.find(' ') != string::npos;
}

// Returns true if the name has only letters and spaces
bool isValidName(string s) {
    if (s.size() < 3) return false;
    for (int i = 0; i < (int)s.size(); i++) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ' '))
            return false;
    }
    return true;
}

// Checks a time in HH:MM form, for example 08:30
bool isValidTime(string t) {
    if (t.size() != 5 || t[2] != ':') return false;
    if (!isNumber(t.substr(0, 2)) || !isNumber(t.substr(3, 2))) return false;
    int h = atoi(t.substr(0, 2).c_str()), m = atoi(t.substr(3, 2).c_str());
    return h < 24 && m < 60;
}

// Converts text to small letters (used for searching)
string toLower(string s) {
    for (int i = 0; i < (int)s.size(); i++)
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = s[i] + 32;
    return s;
}

// FR15: simple password coding. Every character becomes a 3-digit number.
string encodePassword(string p) {
    string coded = "";
    for (int i = 0; i < (int)p.size(); i++)
        coded += to_string((int)p[i] + 100);
    return coded;
}

// Returns today's date as DD-MM-YYYY
string todayDate() {
    time_t now = time(0);
    tm* t = localtime(&now);
    char text[40];
    sprintf(text, "%02d-%02d-%04d", t->tm_mday, t->tm_mon + 1, t->tm_year + 1900);
    return string(text);
}

// Makes a seat label: row 2, col 1 -> "B3"
string seatLabel(int row, int col) {
    return string(1, (char)('A' + col)) + to_string(row + 1);
}

// Reads a seat label like "B3" into row and col (pass by reference)
bool labelToSeat(string label, int& row, int& col) {
    if (label.size() < 2 || label.size() > 3) return false;
    col = label[0] - 'A';
    row = atoi(label.substr(1).c_str()) - 1;
    return col >= 0 && col < COLS && row >= 0 && row < ROWS;
}

// Shows saved seat labels nicely: "B3;B4" -> "B3, B4"
string niceSeats(string labels) {
    string s = "";
    for (int i = 0; i < (int)labels.size(); i++)
        s += (labels[i] == ';') ? string(", ") : string(1, labels[i]);
    return s;
}

// Splits "a,b,c" into parts[]. Returns how many parts were found.
int splitLine(string line, string parts[], int maxParts) {
    int count = 0;
    string current = "";
    for (int i = 0; i < (int)line.size(); i++) {
        if (line[i] == '\r') continue;
        if (line[i] == ',' && count < maxParts - 1) {
            parts[count++] = current;
            current = "";
        }
        else current += line[i];
    }
    parts[count++] = current;
    return count;
}

// RECURSION: counts free seats of route r, starting at seat number 'index'
int countFreeSeats(int r, int index = 0) {
    if (index == SEATS_PER_BUS) return 0;            // base case
    int row = index / COLS, col = index % COLS;
    int here = (seat[r][row][col] == 'O') ? 1 : 0;
    return here + countFreeSeats(r, index + 1);      // recursive call
}

// RECURSION: searches a booking by ticket number. Returns index or -1.
int findBooking(int ticketNo, int i = 0) {
    if (i >= bookingCount) return -1;                // base case: not found
    if (bookings[i].ticketNo == ticketNo) return i;
    return findBooking(ticketNo, i + 1);
}

// Returns the index of a user with this username, or -1
int findUser(string username) {
    for (int i = 0; i < userCount; i++)
        if (users[i].username == username) return i;
    return -1;
}

// Returns the index of a user with this passenger id, or -1
int findUserById(int id) {
    for (int i = 0; i < userCount; i++)
        if (users[i].id == id) return i;
    return -1;
}

// Returns the index of a route with this route id, or -1
int findRouteById(int id) {
    for (int i = 0; i < routeCount; i++)
        if (routes[i].id == id) return i;
    return -1;
}

// Returns "From to To" for a route id
string routeName(int routeId) {
    int r = findRouteById(routeId);
    if (r == -1) return "Unknown route";
    return routes[r].from + " to " + routes[r].to;
}

// Returns the name of a passenger type
string typeName(PassengerType t) {
    switch (t) {
    case WOMAN: return "Woman";
    case CHILD: return "Child";
    default:    return "General";
    }
}

// =====================================================================
// 5. FILE HANDLING
// =====================================================================

// Returns true if a file can be opened
bool fileExists(string name) {
    ifstream f(name);
    return f.good();
}

// Creates routes.txt, users.txt and bookings.txt with sample data if missing
void createDefaultFiles() {
    if (!fileExists("routes.txt")) {
        ofstream out("routes.txt");
        out << "1,Saddar to Pak Secretariat,08:00,MB-101,40,30\n";
        out << "2,Pak Secretariat to Saddar,09:00,MB-102,40,30\n";
        out << "3,Saddar to Faizabad,10:30,MB-103,40,25\n";
        out << "4,Faizabad to Saddar,12:00,MB-104,40,25\n";
        out << "5,Saddar to Pak Secretariat,17:00,MB-105,40,30\n";
    }
    if (!fileExists("users.txt")) {
        ofstream out("users.txt");
        out << "101,Ali Khan,ali," << encodePassword("ali123") << ",N\n";
    }
    if (!fileExists("bookings.txt")) {
        ofstream out("bookings.txt");
    }
}

// Reads all routes from routes.txt
void loadRoutes() {
    ifstream in("routes.txt");
    string line, p[6];
    while (routeCount < MAX_ROUTES && getline(in, line)) {
        if (splitLine(line, p, 6) < 6) continue;
        Route& r = routes[routeCount];
        r.id = atoi(p[0].c_str());
        size_t pos = p[1].find(" to ");
        r.from = (pos == string::npos) ? p[1] : p[1].substr(0, pos);
        r.to = (pos == string::npos) ? "" : p[1].substr(pos + 4);
        r.time = p[2];
        r.busNo = p[3];
        r.seats = atoi(p[4].c_str());
        r.fare = atoi(p[5].c_str());
        routeCount++;
    }
}

// Writes all routes to routes.txt
void saveRoutes() {
    ofstream out("routes.txt");
    for (int i = 0; i < routeCount; i++) {
        Route r = routes[i];
        out << r.id << "," << r.from << " to " << r.to << "," << r.time << ","
            << r.busNo << "," << r.seats << "," << r.fare << "\n";
    }
}

// Writes the seat map of every route: id,OOXXOO... (40 characters)
void saveSeats() {
    ofstream out("seats.txt");
    for (int r = 0; r < routeCount; r++) {
        out << routes[r].id << ",";
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                out << seat[r][i][j];
        out << "\n";
    }
}

// Reads seats.txt. If it does not exist, all seats are free and it is created.
void loadSeats() {
    for (int r = 0; r < MAX_ROUTES; r++)
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                seat[r][i][j] = 'O';
    if (!fileExists("seats.txt")) {
        saveSeats();
        return;
    }
    ifstream in("seats.txt");
    string line, p[2];
    while (getline(in, line)) {
        if (splitLine(line, p, 2) < 2) continue;
        int r = findRouteById(atoi(p[0].c_str()));
        if (r == -1) continue;
        for (int k = 0; k < SEATS_PER_BUS && k < (int)p[1].size(); k++)
            seat[r][k / COLS][k % COLS] = (p[1][k] == 'X') ? 'X' : 'O';
    }
}

// Reads all passengers from users.txt
void loadUsers() {
    ifstream in("users.txt");
    string line, p[5];
    while (userCount < MAX_USERS && getline(in, line)) {
        int n = splitLine(line, p, 5);
        if (n < 4) continue;
        users[userCount].id = atoi(p[0].c_str());
        users[userCount].name = p[1];
        users[userCount].username = p[2];
        users[userCount].password = p[3];
        users[userCount].student = (n > 4 && p[4] == "Y");
        if (users[userCount].id >= nextPassengerId) nextPassengerId = users[userCount].id + 1;
        userCount++;
    }
}

// Writes all passengers to users.txt
void saveUsers() {
    ofstream out("users.txt");
    for (int i = 0; i < userCount; i++)
        out << users[i].id << "," << users[i].name << "," << users[i].username << ","
        << users[i].password << "," << (users[i].student ? "Y" : "N") << "\n";
}

// Reads all bookings from bookings.txt and finds the next ticket number
void loadBookings() {
    ifstream in("bookings.txt");
    string line, p[9];
    while (bookingCount < MAX_BOOKINGS && getline(in, line)) {
        int n = splitLine(line, p, 9);
        if (n < 7) continue;
        Booking& b = bookings[bookingCount];
        b.ticketNo = atoi(p[0].c_str());
        b.passengerId = atoi(p[1].c_str());
        b.routeId = atoi(p[2].c_str());
        b.seatLabels = p[3];
        b.seatCount = atoi(p[4].c_str());
        b.total = atof(p[5].c_str());
        b.status = p[6];
        b.date = (n > 7) ? p[7] : "-";
        b.fareType = (n > 8) ? p[8] : "Regular";
        if (b.ticketNo >= nextTicketNo) nextTicketNo = b.ticketNo + 1;
        if (b.passengerId >= nextPassengerId) nextPassengerId = b.passengerId + 1;
        bookingCount++;
    }
}

// Writes all bookings to bookings.txt
void saveBookings() {
    ofstream out("bookings.txt");
    for (int i = 0; i < bookingCount; i++) {
        Booking b = bookings[i];
        out << b.ticketNo << "," << b.passengerId << "," << b.routeId << ","
            << b.seatLabels << "," << b.seatCount << "," << b.total << ","
            << b.status << "," << b.date << "," << b.fareType << "\n";
    }
}

// Creates missing files and loads all data (FR9)
void loadAllData() {
    createDefaultFiles();
    loadRoutes();
    loadSeats();
    loadUsers();
    loadBookings();
}

// FR11: "prints" the ticket into a text file, for example Ticket_5001.txt
void printTicket(int index) {
    Booking b = bookings[index];
    string fileName = "Ticket_" + to_string(b.ticketNo) + ".txt";
    ofstream out(fileName);
    int u = findUserById(b.passengerId);
    int r = findRouteById(b.routeId);
    out << "===== ONLINE METRO BUS - E-TICKET =====\n";
    out << "Ticket No  : " << b.ticketNo << "\n";
    out << "Passenger  : " << (u != -1 ? users[u].name : "Deleted user") << "\n";
    out << "Route      : " << routeName(b.routeId) << "\n";
    out << "Bus No     : " << (r != -1 ? routes[r].busNo : "-") << "\n";
    out << "Departure  : " << (r != -1 ? routes[r].time : "-") << "\n";
    out << "Date       : " << b.date << "\n";
    out << "Seats      : " << b.seatLabels << "\n";
    out << "Fare type  : " << b.fareType << "\n";
    out << "Total fare : " << money(b.total) << "\n";
    out << "Status     : " << b.status << "\n";
    showMessage("Ticket printed to " + fileName, true);
}

// =====================================================================
// 6. PROGRAM LOGIC
// =====================================================================

// Changes the screen at the end of the frame and clears the text boxes
void goTo(Screen s) {
    nextScreen = s;
    for (int i = 0; i < 5; i++) field[i] = "";
    focus = 0;
    messageTimer = 0;
    if (s == CANCEL) lastCancelled = -1;
    if (s == ADMIN_HOME) adminSelectedRoute = -1;
    if (s == REGISTER) regStudent = false;
    if (s == USERS) { userPage = 0; pendingDelete = -1; }
}

// FR1: adds a new passenger after checking the input
void registerPassenger() {
    string name = field[0], username = field[1], password = field[2];
    if (!isValidName(name))
        showMessage("Enter your full name (letters only, at least 3).", false);
    else if (username.size() < 3 || hasSpace(username))
        showMessage("Username must have 3+ characters and no spaces.", false);
    else if (password.size() < 4 || hasSpace(password))
        showMessage("Password must have 4+ characters and no spaces.", false);
    else if (findUser(username) != -1 || username == ADMIN_USERNAME)
        showMessage("This username is already taken.", false);
    else if (userCount == MAX_USERS)
        showMessage("Sorry, the user list is full.", false);
    else {
        Passenger& p = users[userCount];
        p.id = nextPassengerId++;
        p.name = name;
        p.username = username;
        p.password = encodePassword(password);
        p.student = regStudent;                                  // BR4: Y or N at registration
        userCount++;
        saveUsers();
        goTo(LOGIN);
        showMessage("Registered as " + string(p.student ? "a student" : "a regular passenger") +
            "! Your passenger ID is " + to_string(p.id) + ".", true);
    }
}

// FR2: checks username and password. Returns the user index (0 for admin) or -1.
int login(bool admin) {
    if (admin)
        return (field[0] == ADMIN_USERNAME && field[1] == ADMIN_PASSWORD) ? 0 : -1;
    int i = findUser(field[0]);
    if (i != -1 && users[i].password == encodePassword(field[1])) return i;
    return -1;
}

// Called by the login buttons. A wrong password keeps the user on this screen.
void tryLogin(bool admin) {
    if (field[0].empty() || field[1].empty()) {
        showMessage("Please enter both username and password.", false);
        return;
    }
    int result = login(admin);
    if (result == -1) {
        field[1] = "";
        showMessage("Wrong username or password. Please try again.", false);
        return;
    }
    if (admin) {
        goTo(ADMIN_HOME);
        showMessage("Welcome, Administrator.", true);
    }
    else {
        currentUser = result;
        goTo(PASSENGER_HOME);
        showMessage("Welcome, " + users[result].name + "!", true);
    }
}

// Returns the position of a seat in the selected list, or -1
int findSelected(int row, int col) {
    for (int i = 0; i < selCount; i++)
        if (selRow[i] == row && selCol[i] == col) return i;
    return -1;
}

// Removes seat number i from the selected list
void removeSelected(int i) {
    for (int k = i; k < selCount - 1; k++) {     // shift the rest one place left
        selRow[k] = selRow[k + 1];
        selCol[k] = selCol[k + 1];
    }
    selCount--;
}

// Returns true if the seat is free
bool isSeatFree(int r, int row, int col) {
    return seat[r][row][col] == 'O';
}

// Called when a seat is clicked: selects or unselects it after checking rules
void clickSeat(int row, int col) {
    string label = seatLabel(row, col);
    int i = findSelected(row, col);
    if (!isSeatFree(currentRoute, row, col))
        showMessage("Seat " + label + " is already booked.", false);                  // BR2
    else if (i != -1)
        removeSelected(i);
    else if (row < RESERVED_ROWS && passengerType == GENERAL)
        showMessage("Rows 1 and 2 are reserved for women and children.", false);      // BR5
    else if (selCount == MAX_SELECT)
        showMessage("Only 1 to 4 seats are allowed in one booking.", false);          // BR1
    else {
        selRow[selCount] = row;
        selCol[selCount] = col;
        selCount++;
    }
}

// Changes the passenger type. A general passenger loses reserved seats.
void setPassengerType(PassengerType t) {
    passengerType = t;
    if (t != GENERAL) return;
    for (int i = selCount - 1; i >= 0; i--)
        if (selRow[i] < RESERVED_ROWS) removeSelected(i);
}

// BR3 + BR4: fare = route fare x seats, minus 20% for a student
double calculateFare(int r, int n, bool student) {
    double total = routes[r].fare * n;
    if (student) total = total - total * STUDENT_DISCOUNT;
    return total;
}

// Returns the selected seats as text, for example "B3, B4"
string selectedText() {
    if (selCount == 0) return "None";
    string s = "";
    for (int i = 0; i < selCount; i++) {
        if (i > 0) s += ", ";
        s += seatLabel(selRow[i], selCol[i]);
    }
    return s;
}

// Checks all booking rules before confirming
bool selectionIsValid() {
    if (countFreeSeats(currentRoute) == 0) {
        showMessage("Booking is closed: this bus is full.", false);                   // BR7
        return false;
    }
    if (selCount < 1 || selCount > MAX_SELECT) {
        showMessage("Please select 1 to 4 seats.", false);                             // BR1
        return false;
    }
    for (int i = 0; i < selCount; i++) {
        if (!isSeatFree(currentRoute, selRow[i], selCol[i])) {
            showMessage("Seat " + seatLabel(selRow[i], selCol[i]) + " is already booked.", false);
            return false;
        }
        if (selRow[i] < RESERVED_ROWS && passengerType == GENERAL) {
            showMessage("Rows 1 and 2 are reserved for women and children.", false);
            return false;
        }
    }
    return true;
}

// FR5: books the selected seats and creates a unique ticket number
void reserveSeats() {
    if (!selectionIsValid()) return;
    if (bookingCount == MAX_BOOKINGS) {
        showMessage("Sorry, no more bookings can be stored.", false);
        return;
    }
    Booking& b = bookings[bookingCount];
    b.ticketNo = nextTicketNo++;
    b.passengerId = users[currentUser].id;
    b.routeId = routes[currentRoute].id;
    b.seatLabels = "";
    for (int i = 0; i < selCount; i++) {
        seat[currentRoute][selRow[i]][selCol[i]] = 'X';            // FR6: seat is now booked
        if (i > 0) b.seatLabels += ";";
        b.seatLabels += seatLabel(selRow[i], selCol[i]);
    }
    b.seatCount = selCount;
    b.total = calculateFare(currentRoute, selCount, isStudent);
    b.status = "Active";
    b.date = todayDate();
    b.fareType = isStudent ? "Student" : "Regular";
    currentTicket = bookingCount;
    bookingCount++;
    selCount = 0;
    saveBookings();
    saveSeats();
    goTo(TICKET);
    showMessage("Booking confirmed! Your ticket number is " + to_string(b.ticketNo) + ".", true);
}

// Frees all seats of a booking (pointer to a structure as parameter)
void freeBookingSeats(const Booking* b) {
    int r = findRouteById(b->routeId);
    if (r == -1) return;
    string label = "";
    for (int k = 0; k <= (int)b->seatLabels.size(); k++) {
        if (k == (int)b->seatLabels.size() || b->seatLabels[k] == ';') {
            int row, col;
            if (labelToSeat(label, row, col)) seat[r][row][col] = 'O';
            label = "";
        }
        else label += b->seatLabels[k];
    }
}

// FR8 + BR6: cancels a booking by ticket number and returns 80% of the fare
void cancelBooking(int ticketNo) {
    int i = findBooking(ticketNo);
    if (i == -1 || bookings[i].passengerId != users[currentUser].id) {
        showMessage("Ticket " + to_string(ticketNo) + " was not found in your bookings.", false);
        return;
    }
    if (bookings[i].status == "Cancelled") {
        showMessage("This ticket is already cancelled.", false);
        return;
    }
    freeBookingSeats(&bookings[i]);
    bookings[i].status = "Cancelled";
    saveBookings();
    saveSeats();
    lastCancelled = i;
    field[0] = "";
    showMessage("Ticket cancelled. Refund: " + money(bookings[i].total * REFUND_RATE), true);
}

// Checks the ticket number typed in the text box, then cancels
void tryCancel() {
    if (!isNumber(field[0]))
        showMessage("Please enter a valid ticket number (digits only).", false);
    else
        cancelBooking(atoi(field[0].c_str()));
}

// Shows the latest ticket of the logged-in passenger
void openLatestTicket() {
    for (int i = bookingCount - 1; i >= 0; i--) {
        if (bookings[i].passengerId == users[currentUser].id) {
            currentTicket = i;
            goTo(TICKET);
            return;
        }
    }
    showMessage("You have no tickets yet. Book a seat first.", false);
}

// Copies the data of a route into the admin text boxes
void selectRouteForEdit(int i) {
    adminSelectedRoute = i;
    field[0] = routes[i].from;
    field[1] = routes[i].to;
    field[2] = routes[i].time;
    field[3] = routes[i].busNo;
    field[4] = to_string(routes[i].fare);
}

// Checks the five route text boxes of the admin screen
bool routeFormValid() {
    if (field[0].empty() || field[1].empty() || field[3].empty()) {
        showMessage("From, To and Bus No can not be empty.", false);
        return false;
    }
    if (!isValidTime(field[2])) {
        showMessage("Departure time must be in HH:MM form, for example 08:30.", false);
        return false;
    }
    int fare = atoi(field[4].c_str());
    if (!isNumber(field[4]) || fare < 1 || fare > 999) {
        showMessage("Fare must be a number from 1 to 999.", false);
        return false;
    }
    return true;
}

// Copies the text boxes into route number i
void copyFormToRoute(int i) {
    routes[i].from = field[0];
    routes[i].to = field[1];
    routes[i].time = field[2];
    routes[i].busNo = field[3];
    routes[i].fare = atoi(field[4].c_str());
}

// FR12: changes the selected route
void updateRoute() {
    if (adminSelectedRoute == -1) {
        showMessage("Click a route in the table first.", false);
        return;
    }
    if (!routeFormValid()) return;
    copyFormToRoute(adminSelectedRoute);
    saveRoutes();
    showMessage("Route R" + to_string(routes[adminSelectedRoute].id) + " updated.", true);
}

// FR12: adds a new route with all 40 seats free
void addRoute() {
    if (routeCount == MAX_ROUTES) {
        showMessage("Maximum of " + to_string(MAX_ROUTES) + " routes reached.", false);
        return;
    }
    if (!routeFormValid()) return;
    int newId = (routeCount == 0) ? 1 : routes[routeCount - 1].id + 1;
    routes[routeCount].id = newId;
    routes[routeCount].seats = SEATS_PER_BUS;
    copyFormToRoute(routeCount);
    for (int i = 0; i < ROWS; i++)
        for (int j = 0; j < COLS; j++) seat[routeCount][i][j] = 'O';
    adminSelectedRoute = routeCount;
    routeCount++;
    saveRoutes();
    saveSeats();
    showMessage("New route R" + to_string(newId) + " added.", true);
}

// Number of active bookings of one passenger
int activeBookingsOfUser(int passengerId) {
    int count = 0;
    for (int i = 0; i < bookingCount; i++)
        if (bookings[i].passengerId == passengerId && bookings[i].status == "Active") count++;
    return count;
}

// Admin: deletes a passenger account. Active bookings are cancelled first
// (seats become free, normal 80% refund) and old bookings stay in the report.
void deleteUser(int index) {
    if (index < 0 || index >= userCount) return;
    string name = users[index].name;
    int cancelled = 0;
    for (int i = 0; i < bookingCount; i++) {
        if (bookings[i].passengerId == users[index].id && bookings[i].status == "Active") {
            freeBookingSeats(&bookings[i]);
            bookings[i].status = "Cancelled";
            cancelled++;
        }
    }
    for (int k = index; k < userCount - 1; k++)      // shift the rest of the array left
        users[k] = users[k + 1];
    userCount--;
    pendingDelete = -1;
    saveUsers();
    saveBookings();
    saveSeats();
    showMessage("Account of " + name + " deleted. " + to_string(cancelled) + " active booking(s) cancelled.", true);
}

// True if a passenger matches the search text (name, username or id)
bool userMatches(const Passenger& p, string text) {
    if (text.empty()) return true;
    if (text == to_string(p.id)) return true;
    return toLower(p.name).find(toLower(text)) != string::npos ||
        toLower(p.username).find(toLower(text)) != string::npos;
}

// Counts registered students
int countStudents() {
    int count = 0;
    for (int i = 0; i < userCount; i++)
        if (users[i].student) count++;
    return count;
}

// Number of active bookings of one route
int activeBookingsOfRoute(int routeId) {
    int count = 0;
    for (int i = 0; i < bookingCount; i++)
        if (bookings[i].routeId == routeId && bookings[i].status == "Active") count++;
    return count;
}

// Money kept from one booking: all of it if active, 20% if cancelled
double keptMoney(const Booking& b) {
    if (b.status == "Active") return b.total;
    return b.total * (1 - REFUND_RATE);
}

// FR13: revenue of one route (routeId = -1 means all routes)
double revenue(int routeId = -1) {
    double sum = 0;
    for (int i = 0; i < bookingCount; i++)
        if (routeId == -1 || bookings[i].routeId == routeId) sum += keptMoney(bookings[i]);
    return sum;
}

// Counts bookings with a status ("Active" or "Cancelled")
int countStatus(string status) {
    int count = 0;
    for (int i = 0; i < bookingCount; i++)
        if (bookings[i].status == status) count++;
    return count;
}

// Total money returned to passengers
double totalRefunds() {
    double sum = 0;
    for (int i = 0; i < bookingCount; i++)
        if (bookings[i].status == "Cancelled") sum += bookings[i].total * REFUND_RATE;
    return sum;
}

// FR14: true if a booking matches the search text (ticket number or name)
bool matchesSearch(const Booking& b, string text) {
    if (text.empty()) return true;
    if (text == to_string(b.ticketNo)) return true;
    int u = findUserById(b.passengerId);
    return u != -1 && toLower(users[u].name).find(toLower(text)) != string::npos;
}

// =====================================================================
// 7. DRAWING HELPERS
// =====================================================================

// Short way to make a point
sf::Vector2f V(float x, float y) {
    return sf::Vector2f(x, y);
}

// Returns a colour between a and b (t = 0 gives a, t = 1 gives b)
sf::Color mix(sf::Color a, sf::Color b, float t) {
    return sf::Color((sf::Uint8)(a.r + (b.r - a.r) * t), (sf::Uint8)(a.g + (b.g - a.g) * t),
        (sf::Uint8)(a.b + (b.b - a.b) * t), (sf::Uint8)(a.a + (b.a - a.a) * t));
}

// Returns a darker version of a colour (f between 0 and 1)
sf::Color darker(sf::Color c, float f) {
    return sf::Color((sf::Uint8)(c.r * f), (sf::Uint8)(c.g * f), (sf::Uint8)(c.b * f), c.a);
}

// Returns a lighter version of a colour
sf::Color lighter(sf::Color c) {
    return sf::Color(c.r > 225 ? 255 : c.r + 30, c.g > 225 ? 255 : c.g + 30,
        c.b > 225 ? 255 : c.b + 30, c.a);
}

// Makes a Button structure (enabled is a default argument)
Button makeButton(float x, float y, float w, float h, string label, bool enabled = true) {
    Button b;
    b.x = x; b.y = y; b.w = w; b.h = h;
    b.label = label;
    b.enabled = enabled;
    return b;
}

// Returns true if the point (mx, my) is inside the button
bool isClicked(const Button& b, float mx, float my) {
    return b.enabled && mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h;
}

// Returns true if the mouse is inside a rectangle
bool mouseInside(float x, float y, float w, float h) {
    return mouseX >= x && mouseX <= x + w && mouseY >= y && mouseY <= y + h;
}

// Rectangle with a colour gradient (top to bottom, or left to right)
void gradientRect(float x, float y, float w, float h, sf::Color c1, sf::Color c2, bool horizontal = false) {
    sf::VertexArray v(sf::Quads, 4);
    v[0].position = V(x, y);      v[0].color = c1;
    v[1].position = V(x + w, y);  v[1].color = horizontal ? c2 : c1;
    v[2].position = V(x + w, y + h); v[2].color = c2;
    v[3].position = V(x, y + h);  v[3].color = horizontal ? c1 : c2;
    target->draw(v);
}

// Four-corner shape with one colour per corner (used for 3D faces)
void quad(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d,
    sf::Color ca, sf::Color cb, sf::Color cc, sf::Color cd) {
    sf::VertexArray v(sf::Quads, 4);
    v[0].position = a; v[0].color = ca;
    v[1].position = b; v[1].color = cb;
    v[2].position = c; v[2].color = cc;
    v[3].position = d; v[3].color = cd;
    target->draw(v);
}

// OVERLOADED version: four-corner shape with one colour
void quad(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d, sf::Color color) {
    quad(a, b, c, d, color, color, color, color);
}

// Rounded rectangle with a top-to-bottom gradient
void roundRect(float x, float y, float w, float h, float r, sf::Color top, sf::Color bottom) {
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    sf::VertexArray v(sf::TriangleFan);
    v.append(sf::Vertex(V(x + w / 2, y + h / 2), mix(top, bottom, 0.5f)));
    float cx[4] = { x + w - r, x + w - r, x + r, x + r };   // corner centres
    float cy[4] = { y + r, y + h - r, y + h - r, y + r };
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i <= 6; i++) {
            float angle = (-90 + c * 90 + i * 15) * PI / 180;
            float px = cx[c] + r * cos(angle), py = cy[c] + r * sin(angle);
            v.append(sf::Vertex(V(px, py), mix(top, bottom, (py - y) / h)));
        }
    }
    v.append(v[1]);                                          // close the shape
    target->draw(v);
}

// Filled circle with its centre at (cx, cy)
void circle(float cx, float cy, float r, sf::Color color) {
    sf::CircleShape c(r, 40);
    c.setPosition(cx - r, cy - r);
    c.setFillColor(color);
    target->draw(c);
}

// Filled ellipse with its centre at (cx, cy)
void ellipse(float cx, float cy, float rx, float ry, sf::Color color) {
    sf::CircleShape c(1, 40);
    c.setScale(rx, ry);
    c.setPosition(cx - rx, cy - ry);
    c.setFillColor(color);
    target->draw(c);
}

// Top half of a circle (used for wheel arches)
void halfCircle(float cx, float cy, float r, sf::Color color) {
    sf::VertexArray v(sf::TriangleFan);
    v.append(sf::Vertex(V(cx, cy), color));
    for (int i = 0; i <= 20; i++) {
        float angle = PI + i * PI / 20;
        v.append(sf::Vertex(V(cx + r * cos(angle), cy + r * sin(angle)), color));
    }
    target->draw(v);
}

// Soft round light: strong colour in the middle, transparent at the edge
void glow(float cx, float cy, float r, sf::Color color) {
    sf::Color edge = color;
    edge.a = 0;
    sf::VertexArray v(sf::TriangleFan);
    v.append(sf::Vertex(V(cx, cy), color));
    for (int i = 0; i <= 40; i++) {
        float angle = i * 2 * PI / 40;
        v.append(sf::Vertex(V(cx + r * cos(angle), cy + r * sin(angle)), edge));
    }
    target->draw(v);
}

// Soft shadow under a card (three see-through layers)
void softShadow(float x, float y, float w, float h, float r) {
    for (int i = 3; i >= 1; i--)
        roundRect(x - i * 2 + 4, y - i * 2 + 10, w + i * 4, h + i * 4, r + i * 2,
            sf::Color(0, 0, 0, 40), sf::Color(0, 0, 0, 40));
}

// Layered card: shadow, light rim, gradient face and a top highlight
void panel(float x, float y, float w, float h, sf::Color top = PANEL_TOP, sf::Color bottom = PANEL_BOTTOM) {
    softShadow(x, y, w, h, 18);
    roundRect(x - 1, y - 1, w + 2, h + 2, 19, sf::Color(255, 255, 255, 46), sf::Color(255, 255, 255, 10));
    roundRect(x, y, w, h, 18, top, bottom);
    gradientRect(x + 18, y + 1, w - 36, 2, sf::Color(255, 255, 255, 50), sf::Color(255, 255, 255, 0));
}

// Draws one line of text (size, colour and bold are default arguments)
void drawText(string s, float x, float y, int size = 20, sf::Color color = TEXT_COLOR, bool bold = false) {
    sf::Text t(s, font, size);
    t.setPosition(x, y);
    t.setFillColor(color);
    if (bold) t.setStyle(sf::Text::Bold);
    target->draw(t);
}

// OVERLOADED version: draws the label of a button in the middle of the button
void drawText(const Button& b, sf::Color color) {
    sf::Text t(b.label, font, 19);
    t.setStyle(sf::Text::Bold);
    sf::FloatRect r = t.getLocalBounds();
    t.setPosition(b.x + (b.w - r.width) / 2 - r.left, b.y + (b.h - r.height) / 2 - r.top);
    t.setFillColor(color);
    target->draw(t);
}

// Returns the width of a text in pixels
float textWidth(string s, int size, bool bold = false) {
    sf::Text t(s, font, size);
    if (bold) t.setStyle(sf::Text::Bold);
    return t.getLocalBounds().width;
}

// Draws text centred around x
void drawCentered(string s, float cx, float y, int size, sf::Color color, bool bold = false) {
    drawText(s, cx - textWidth(s, size, bold) / 2, y, size, color, bold);
}

// Draws text so that it ends at x (right aligned)
void drawRight(string s, float x, float y, int size, sf::Color color, bool bold = false) {
    drawText(s, x - textWidth(s, size, bold), y, size, color, bold);
}

// Small orange arrow pointing right
void drawArrow(float x, float y) {
    gradientRect(x, y - 2, 24, 4, ORANGE, LIGHT_ORANGE, true);
    sf::ConvexShape head(3);
    head.setPoint(0, V(x + 22, y - 9));
    head.setPoint(1, V(x + 36, y));
    head.setPoint(2, V(x + 22, y + 9));
    head.setFillColor(LIGHT_ORANGE);
    target->draw(head);
}

// Gets the two gradient colours of a button style
void styleColors(ButtonStyle s, sf::Color& top, sf::Color& bottom) {
    switch (s) {
    case STYLE_ORANGE: top = sf::Color(252, 156, 54); bottom = sf::Color(214, 84, 22); break;
    case STYLE_RED:    top = sf::Color(214, 44, 64);  bottom = sf::Color(132, 16, 38); break;
    case STYLE_PURPLE: top = sf::Color(146, 74, 206); bottom = sf::Color(82, 30, 132); break;
    default:           top = sf::Color(84, 42, 96);   bottom = sf::Color(52, 22, 62); break;
    }
}

// Draws a raised 3D button and returns true when it is clicked.
// primary = true means the Enter key also presses this button.
bool button(const Button& b, ButtonStyle style = STYLE_PURPLE, bool primary = false) {
    sf::Color top, bottom;
    styleColors(style, top, bottom);
    if (!b.enabled) { top = sf::Color(86, 74, 92); bottom = sf::Color(58, 50, 64); }
    bool hover = isClicked(b, mouseX, mouseY);
    bool down = hover && sf::Mouse::isButtonPressed(sf::Mouse::Left);
    float lift = down ? 4.f : (hover ? -2.f : 0.f);           // face moves when used
    roundRect(b.x + 2, b.y + 10, b.w, b.h, 12, SHADOW, SHADOW);               // shadow
    roundRect(b.x, b.y + 6, b.w, b.h, 12, darker(bottom, 0.7f), darker(bottom, 0.5f)); // side
    roundRect(b.x, b.y + lift, b.w, b.h, 12, hover ? lighter(top) : top, bottom);    // face
    roundRect(b.x + 6, b.y + lift + 3, b.w - 12, b.h * 0.42f, 9,
        sf::Color(255, 255, 255, 60), sf::Color(255, 255, 255, 0));            // shine
    Button face = b;
    face.y += lift;
    drawText(face, b.enabled ? TEXT_COLOR : MUTED);
    return (clicked && isClicked(b, clickX, clickY)) || (primary && enterPressed && b.enabled);
}

// Draws a text box. id = index in field[]. hidden = show stars (password).
void inputBox(string label, int id, float x, float y, float w, bool hidden = false, string hint = "") {
    boxCount++;
    if (label != "") drawText(label, x, y - 28, 16, MUTED);
    if (clicked && clickX >= x && clickX <= x + w && clickY >= y && clickY <= y + 50) focus = id;
    bool active = (focus == id);
    roundRect(x - 2, y - 2, w + 4, 54, 12, active ? ORANGE : sf::Color(255, 255, 255, 50),
        active ? DEEP_RED : sf::Color(255, 255, 255, 18));
    roundRect(x, y, w, 50, 10, sf::Color(18, 6, 24), sf::Color(38, 14, 46));
    string shown = hidden ? string(field[id].size(), '*') : field[id];
    if (shown.empty() && !active) drawText(hint, x + 16, y + 13, 18, sf::Color(150, 120, 158));
    if (active && (frameCounter / 30) % 2 == 0) shown += "|";
    drawText(shown, x + 16, y + 12, 20, TEXT_COLOR);
}

// Small rounded label, used for features and status. Returns its width.
float chip(string text, float x, float y, sf::Color top, sf::Color bottom) {
    float w = textWidth(text, 16, true) + 32;
    roundRect(x, y, w, 36, 18, top, bottom);
    drawText(text, x + 16, y + 7, 16, TEXT_COLOR, true);
    return w;
}

// Coloured pill that shows "Active" or "Cancelled"
void statusPill(string status, float x, float y) {
    if (status == "Active") chip("ACTIVE", x, y, sf::Color(44, 150, 90), sf::Color(24, 100, 60));
    else chip("CANCELLED", x, y, DEEP_RED, MAROON);
}

// Label on the left and value on the right of one line
void summaryRow(string label, string value, float x1, float x2, float y, sf::Color color = TEXT_COLOR) {
    drawText(label, x1, y, 18, MUTED);
    drawRight(value, x2, y, 18, color, true);
}

// Thin divider line
void divider(float x, float y, float w) {
    gradientRect(x, y, w, 1, sf::Color(255, 255, 255, 60), sf::Color(255, 255, 255, 5), true);
}

// Dashboard tile with a coloured bar, a big value and a label
void statTile(float x, float y, float w, float h, string label, string value, sf::Color accent) {
    panel(x, y, w, h);
    roundRect(x, y + 16, 6, h - 32, 3, lighter(accent), accent);
    glow(x + w - 40, y + 30, 70, sf::Color(accent.r, accent.g, accent.b, 50));
    bool big = (h > 100);
    drawText(value, x + 28, big ? y + 18 : y + 10, big ? 40 : 30, TEXT_COLOR, true);
    drawText(label, x + 28, big ? y + h - 38 : y + h - 30, 16, MUTED);
}

// The METRO RESERVE logo
void drawLogo(float x, float y) {
    roundRect(x + 2, y + 6, 52, 52, 14, SHADOW, SHADOW);
    roundRect(x, y, 52, 52, 14, LIGHT_ORANGE, DEEP_RED);
    roundRect(x + 5, y + 4, 42, 18, 8, sf::Color(255, 255, 255, 80), sf::Color(255, 255, 255, 0));
    drawCentered("M", x + 26, y + 8, 30, TEXT_COLOR, true);
    drawText("METRO", x + 66, y + 2, 24, TEXT_COLOR, true);
    drawText("RESERVE", x + 67, y + 30, 15, LIGHT_ORANGE, true);
}

// Background of every screen: dark gradient with soft coloured lights
void drawBackground() {
    gradientRect(0, 0, VIEW_W, VIEW_H, BG_TOP, BG_BOTTOM);
    glow(1380, 120, 520, sf::Color(PURPLE.r, PURPLE.g, PURPLE.b, 55));
    glow(150, 860, 560, sf::Color(DEEP_RED.r, DEEP_RED.g, DEEP_RED.b, 50));
    glow(820, 480, 420, sf::Color(ORANGE.r, ORANGE.g, ORANGE.b, 14));
}

// =====================================================================
// 8. BUS ILLUSTRATION (drawn once into busTexture, size 780 x 340)
// =====================================================================

// One side window with a glass gradient and a reflection
void busWindow(float x) {
    roundRect(x, 104, 82, 74, 6, GLASS_TOP, GLASS_BOTTOM);
    quad(V(x + 30, 106), V(x + 46, 106), V(x + 22, 176), V(x + 6, 176), sf::Color(255, 255, 255, 38));
    quad(V(x + 52, 106), V(x + 58, 106), V(x + 34, 176), V(x + 28, 176), sf::Color(255, 255, 255, 22));
}

// One double door with glass and lower panels
void busDoor(float x) {
    roundRect(x, 98, 72, 172, 6, sf::Color(62, 14, 30), sf::Color(38, 8, 20));
    roundRect(x + 4, 104, 30, 118, 4, GLASS_TOP, GLASS_BOTTOM);
    roundRect(x + 38, 104, 30, 118, 4, GLASS_TOP, GLASS_BOTTOM);
    gradientRect(x + 4, 228, 30, 38, sf::Color(160, 28, 50), sf::Color(104, 14, 34));
    gradientRect(x + 38, 228, 30, 38, sf::Color(160, 28, 50), sf::Color(104, 14, 34));
    gradientRect(x + 35, 98, 2, 172, sf::Color(0, 0, 0, 120), sf::Color(0, 0, 0, 120));
}

// One wheel with arch, tyre, rim, hub and bolts
void busWheel(float cx) {
    halfCircle(cx, 274, 50, sf::Color(26, 6, 14));          // wheel arch
    circle(cx, 280, 39, sf::Color(20, 18, 24));             // tyre
    circle(cx, 280, 25, sf::Color(178, 176, 190));          // rim
    circle(cx, 280, 20, sf::Color(118, 116, 132));
    circle(cx, 280, 8, sf::Color(214, 212, 224));           // hub
    for (int i = 0; i < 5; i++) {
        float a = i * 2 * PI / 5;
        circle(cx + 14 * cos(a), 280 + 14 * sin(a), 2.5f, sf::Color(220, 220, 230));
    }
}

// Roof top and front face of the bus (these give the 3D depth)
void busDepthFaces() {
    quad(V(46, 62), V(700, 62), V(744, 34), V(90, 34),
        sf::Color(206, 58, 78), sf::Color(214, 66, 84), sf::Color(240, 112, 116), sf::Color(232, 100, 108));
    quad(V(330, 50), V(480, 50), V(492, 42), V(342, 42), sf::Color(120, 118, 136));   // roof AC unit
    gradientRect(330, 50, 150, 8, sf::Color(96, 94, 110), sf::Color(66, 64, 80));
    quad(V(700, 62), V(744, 34), V(744, 244), V(700, 272),
        sf::Color(150, 22, 46), sf::Color(128, 18, 40), sf::Color(86, 12, 28), sf::Color(100, 14, 32));
    quad(V(706, 82), V(738, 60), V(738, 156), V(706, 178),
        sf::Color(110, 98, 168), sf::Color(130, 116, 188), sf::Color(30, 22, 62), sf::Color(24, 18, 50));
    quad(V(713, 90), V(720, 85), V(720, 152), V(713, 157), sf::Color(255, 255, 255, 45));
    quad(V(706, 68), V(738, 46), V(738, 56), V(706, 78), sf::Color(18, 8, 12));      // route display
    quad(V(709, 69), V(735, 51), V(735, 54), V(709, 72), ORANGE);
}

// Headlights, tail light and mirror
void busLights() {
    glow(726, 222, 34, sf::Color(255, 220, 150, 120));
    ellipse(722, 226, 7, 10, sf::Color(255, 248, 220));
    ellipse(735, 217, 6, 9, sf::Color(255, 248, 220));
    ellipse(728, 198, 4, 5, ORANGE);
    glow(44, 218, 30, sf::Color(255, 40, 40, 110));
    roundRect(40, 196, 9, 44, 3, sf::Color(255, 90, 90), sf::Color(170, 20, 30));
    gradientRect(744, 72, 5, 34, sf::Color(40, 36, 46), sf::Color(20, 18, 26));
    roundRect(745, 98, 14, 26, 4, sf::Color(64, 60, 72), sf::Color(30, 28, 36));
}

// Side body with gloss, stripes, windows, doors, text and wheels
void busSide() {
    roundRect(40, 60, 662, 212, 16, sf::Color(206, 38, 60), sf::Color(112, 16, 40));
    roundRect(48, 64, 646, 30, 12, sf::Color(255, 255, 255, 70), sf::Color(255, 255, 255, 0));
    roundRect(52, 96, 552, 90, 10, sf::Color(28, 10, 34), sf::Color(20, 8, 26));
    float windowX[5] = { 60, 150, 240, 418, 508 };
    for (int i = 0; i < 5; i++) busWindow(windowX[i]);
    gradientRect(40, 196, 662, 12, LIGHT_ORANGE, ORANGE);
    gradientRect(40, 208, 662, 6, PURPLE, DARK_PURPLE);
    busDoor(334);
    busDoor(614);
    drawText("METRO BUS", 220, 224, 20, TEXT_COLOR, true);
    drawText("EXPRESS", 418, 226, 16, LIGHT_ORANGE, true);
    gradientRect(48, 254, 646, 16, sf::Color(86, 10, 30), sf::Color(52, 6, 18));
    busWheel(160);
    busWheel(560);
}

// Builds the whole bus picture once at start-up
void buildBusTexture() {
    busTexture = new sf::RenderTexture;    // dynamic memory
    busTexture->create(780, 340);
    busTexture->setSmooth(true);
    busTexture->clear(sf::Color::Transparent);
    target = busTexture;                   // draw helpers now draw into the texture
    ellipse(392, 318, 380, 20, sf::Color(0, 0, 0, 130));    // ground shadow
    busDepthFaces();
    busSide();
    busLights();
    busTexture->display();
    target = &window;                      // back to the window
}

// Draws the bus picture at (x, y) with a size scale
void drawBus(float x, float y, float scale) {
    sf::Sprite sprite(busTexture->getTexture());
    sprite.setPosition(x, y);
    sprite.setScale(scale, scale);
    target->draw(sprite);
}

// =====================================================================
// 9. SCREENS
// =====================================================================

// Navigation tab. It looks pressed (orange) when its screen is open.
void tab(string label, float x, float w, Screen s) {
    bool active = (screen == s) || (s == ROUTES && (screen == SEATMAP || screen == CONFIRM));
    if (button(makeButton(x, 22, w, 46, label), active ? STYLE_ORANGE : STYLE_DARK)) goTo(s);
}

// Top bar with logo, tabs and logout (for passenger and admin screens)
void drawHeader(bool admin) {
    gradientRect(0, 0, VIEW_W, 92, sf::Color(44, 14, 52), sf::Color(26, 8, 32));
    gradientRect(0, 90, VIEW_W, 3, DEEP_RED, ORANGE, true);
    drawLogo(40, 19);
    string who = admin ? "Administrator" : users[currentUser].name;
    drawText("Signed in as", 300, 24, 14, MUTED);
    drawText(who, 300, 42, 20, LIGHT_ORANGE, true);
    if (admin) {
        tab("Dashboard", 870, 165, ADMIN_HOME);
        tab("Passengers", 1050, 180, USERS);
        tab("Reports", 1245, 160, REPORT);
    }
    else {
        tab("Dashboard", 850, 165, PASSENGER_HOME);
        tab("Routes", 1030, 140, ROUTES);
        tab("Cancel Booking", 1185, 220, CANCEL);
    }
    if (button(makeButton(1430, 22, 130, 46, "Logout"), STYLE_RED)) goTo(MAIN);
}

// Screen title with a small subtitle
void screenTitle(string title, string subtitle) {
    drawText(title, 60, 112, 34, TEXT_COLOR, true);
    drawText(subtitle, 62, 156, 18, MUTED);
}

// "Today's departures" board on the main screen
void drawDepartureBoard() {
    panel(1010, 60, 530, 300);
    drawText("TODAY'S DEPARTURES", 1040, 82, 18, LIGHT_ORANGE, true);
    divider(1040, 114, 470);
    for (int i = 0; i < routeCount && i < 5; i++) {
        float y = 126 + i * 44;
        drawText(routes[i].time, 1040, y, 19, ORANGE, true);
        drawText(routes[i].from + " - " + routes[i].to, 1120, y, 18, TEXT_COLOR);
        drawRight(routes[i].busNo, 1510, y, 16, MUTED);
    }
}

// Road under the bus on the main screen (drawn in perspective)
void drawRoad() {
    quad(V(700, 690), V(1560, 690), V(1600, 810), V(640, 810),
        sf::Color(48, 32, 52), sf::Color(48, 32, 52), sf::Color(22, 14, 26), sf::Color(22, 14, 26));
    gradientRect(700, 688, 860, 3, sf::Color(255, 255, 255, 40), sf::Color(255, 255, 255, 10), true);
    for (int i = 0; i < 9; i++)
        gradientRect(680 + i * 100, 772, 56, 6, LIGHT_ORANGE, ORANGE);
}

// SCREEN 1: Welcome / main dashboard with the four main options
void drawMainScreen() {
    drawLogo(70, 50);
    drawText("ONLINE METRO BUS", 72, 170, 24, LIGHT_ORANGE, true);
    drawText("Seat Reservation", 70, 200, 62, TEXT_COLOR, true);
    drawText("System", 70, 272, 62, TEXT_COLOR, true);
    drawText("Reserve your metro bus seat online - no queue, no waiting.", 72, 360, 20, MUTED);
    float x = 72;
    x += chip("40 seats per bus", x, 405, PURPLE, DARK_PURPLE) + 12;
    x += chip("20% student discount", x, 405, DEEP_RED, MAROON) + 12;
    chip("80% refund", x, 405, sf::Color(214, 100, 30), sf::Color(150, 56, 16));
    panel(70, 475, 560, 335);
    if (button(makeButton(100, 500, 500, 58, "Register as Passenger"), STYLE_ORANGE)) goTo(REGISTER);
    if (button(makeButton(100, 576, 500, 58, "Passenger Login"), STYLE_PURPLE)) goTo(LOGIN);
    if (button(makeButton(100, 652, 500, 58, "Administrator Login"), STYLE_PURPLE)) goTo(ADMIN_LOGIN);
    if (button(makeButton(100, 728, 500, 58, "Exit"), STYLE_RED)) window.close();
    drawDepartureBoard();
    drawRoad();
    drawBus(760, 406, 1.05f);
}

// Shared card for the register and login screens: art on the left, form on the right
void drawAuthCard(string title, string subtitle) {
    softShadow(250, 110, 1100, 690, 22);
    roundRect(249, 109, 1102, 692, 23, sf::Color(255, 255, 255, 46), sf::Color(255, 255, 255, 10));
    roundRect(250, 110, 1100, 690, 22, PANEL_TOP, PANEL_BOTTOM);
    roundRect(250, 110, 440, 690, 22, sf::Color(158, 26, 56), DARK_PURPLE);
    gradientRect(668, 110, 22, 690, sf::Color(158, 26, 56), DARK_PURPLE);   // square right edge
    glow(470, 300, 260, sf::Color(255, 150, 60, 50));
    drawLogo(290, 150);
    drawText("Fast. Simple.", 290, 250, 34, TEXT_COLOR, true);
    drawText("Queue-free travel.", 290, 292, 34, LIGHT_ORANGE, true);
    drawBus(284, 430, 0.5f);
    drawText("Book up to 4 seats in one go,", 290, 640, 18, MUTED);
    drawText("print your digital ticket and cancel", 290, 664, 18, MUTED);
    drawText("anytime with an 80% refund.", 290, 688, 18, MUTED);
    drawText(title, 750, 160, 38, TEXT_COLOR, true);
    drawText(subtitle, 752, 210, 18, MUTED);
}

// SCREEN 2: Passenger registration (FR1). The student enters Yes or No here (BR4).
void drawRegisterScreen() {
    drawAuthCard("Create Account", "Register as a new passenger.");
    inputBox("Full Name", 0, 750, 278, 540, false, "e.g. Ali Khan");
    inputBox("Username", 1, 750, 366, 540, false, "no spaces, 3+ characters");
    inputBox("Password", 2, 750, 454, 540, true, "4+ characters");
    drawText("Are you a student?  (20% discount on every booking)", 750, 520, 16, MUTED);
    if (button(makeButton(750, 546, 260, 46, "Yes, Student"), regStudent ? STYLE_ORANGE : STYLE_DARK))
        regStudent = true;
    if (button(makeButton(1030, 546, 260, 46, "No, Regular"), regStudent ? STYLE_DARK : STYLE_ORANGE))
        regStudent = false;
    if (button(makeButton(750, 618, 260, 56, "Register"), STYLE_ORANGE, true)) registerPassenger();
    if (button(makeButton(1030, 618, 260, 56, "Back"), STYLE_DARK)) goTo(MAIN);
    drawText("Already registered?", 750, 696, 16, MUTED);
    if (button(makeButton(750, 722, 540, 44, "Go to Passenger Login"), STYLE_PURPLE)) goTo(LOGIN);
}

// SCREEN 3: Passenger login (FR2)
void drawLoginScreen() {
    drawAuthCard("Passenger Login", "Welcome back! Log in to book your seat.");
    inputBox("Username", 0, 750, 320, 540, false, "your username");
    inputBox("Password", 1, 750, 420, 540, true, "your password");
    if (button(makeButton(750, 510, 260, 58, "Login"), STYLE_ORANGE, true)) tryLogin(false);
    if (button(makeButton(1030, 510, 260, 58, "Back"), STYLE_DARK)) goTo(MAIN);
    drawText("New passenger?", 750, 610, 17, MUTED);
    if (button(makeButton(750, 640, 540, 48, "Create an Account"), STYLE_PURPLE)) goTo(REGISTER);
    drawText("Sample account:  ali  /  ali123", 750, 730, 16, sf::Color(170, 140, 176));
}

// SCREEN 4: Administrator login (FR2)
void drawAdminLoginScreen() {
    drawAuthCard("Administrator Login", "Only the administrator can manage routes and reports.");
    inputBox("Admin Username", 0, 750, 320, 540, false, "admin username");
    inputBox("Admin Password", 1, 750, 420, 540, true, "admin password");
    if (button(makeButton(750, 510, 260, 58, "Login"), STYLE_ORANGE, true)) tryLogin(true);
    if (button(makeButton(1030, 510, 260, 58, "Back"), STYLE_DARK)) goTo(MAIN);
    drawText("Default administrator:  admin  /  admin123", 750, 610, 16, sf::Color(170, 140, 176));
}

// One row in the "recent bookings" list of the passenger dashboard
void recentBookingRow(int i, float y) {
    Booking b = bookings[i];
    roundRect(600, y, 910, 48, 10, sf::Color(255, 255, 255, 14), sf::Color(255, 255, 255, 6));
    drawText("#" + to_string(b.ticketNo), 620, y + 12, 19, LIGHT_ORANGE, true);
    drawText(routeName(b.routeId), 720, y + 13, 17, TEXT_COLOR);
    drawText(niceSeats(b.seatLabels), 1010, y + 13, 17, MUTED);
    drawText(money(b.total), 1110, y + 13, 17, TEXT_COLOR, true);
    statusPill(b.status, 1220, y + 6);
    if (button(makeButton(1410, y + 6, 86, 36, "View"), STYLE_PURPLE)) {
        currentTicket = i;
        goTo(TICKET);
    }
}

// SCREEN 5: Passenger dashboard with statistics and quick actions
void drawPassengerHome() {
    drawHeader(false);
    Passenger p = users[currentUser];
    softShadow(60, 120, 1480, 230, 22);
    roundRect(60, 120, 1480, 230, 22, sf::Color(160, 28, 58), sf::Color(66, 24, 104));
    glow(1290, 230, 320, sf::Color(255, 150, 60, 60));
    drawText("Welcome back,", 100, 150, 22, LIGHT_ORANGE, true);
    drawText(p.name, 100, 180, 50, TEXT_COLOR, true);
    drawText("Passenger ID: " + to_string(p.id) + "    Username: " + p.username, 102, 250, 18, MUTED);
    if (p.student) chip("STUDENT  -  20% OFF", 102, 284, ORANGE, DEEP_RED);
    else chip("REGULAR PASSENGER", 102, 284, PURPLE, DARK_PURPLE);
    drawBus(1030, 140, 0.6f);

    int active = 0, total = 0, openRoutes = 0;
    double spent = 0;
    for (int i = 0; i < bookingCount; i++) {
        if (bookings[i].passengerId != p.id) continue;
        total++;
        spent += keptMoney(bookings[i]);
        if (bookings[i].status == "Active") active++;
    }
    for (int r = 0; r < routeCount; r++)
        if (countFreeSeats(r) > 0) openRoutes++;
    statTile(60, 380, 350, 120, "Active Tickets", to_string(active), ORANGE);
    statTile(436, 380, 350, 120, "Total Bookings", to_string(total), PURPLE);
    statTile(812, 380, 350, 120, "Amount Paid", money(spent), DEEP_RED);
    statTile(1188, 380, 352, 120, "Routes Open", to_string(openRoutes), LIGHT_ORANGE);

    panel(60, 530, 500, 290);
    drawText("Quick Actions", 90, 552, 22, TEXT_COLOR, true);
    if (button(makeButton(90, 600, 440, 56, "Book a Seat"), STYLE_ORANGE)) goTo(ROUTES);
    if (button(makeButton(90, 672, 440, 56, "Cancel a Booking"), STYLE_PURPLE)) goTo(CANCEL);
    if (button(makeButton(90, 744, 440, 56, "View Latest Ticket"), STYLE_DARK)) openLatestTicket();

    panel(580, 530, 960, 290);
    drawText("My Recent Bookings", 610, 552, 22, TEXT_COLOR, true);
    int shown = 0;
    for (int i = bookingCount - 1; i >= 0 && shown < 4; i--) {
        if (bookings[i].passengerId != p.id) continue;
        recentBookingRow(i, 598 + shown * 54);
        shown++;
    }
    if (shown == 0) drawText("No bookings yet. Click 'Book a Seat' to start.", 610, 610, 19, MUTED);
}

// One route card on the routes screen (FR3)
void routeCard(int i, float x, float y) {
    Route r = routes[i];
    int freeSeats = countFreeSeats(i);
    panel(x, y, 730, 145);
    roundRect(x, y + 14, 7, 117, 3, LIGHT_ORANGE, DEEP_RED);
    roundRect(x + 28, y + 24, 66, 66, 18, sf::Color(146, 74, 206), DARK_PURPLE);
    drawCentered("R" + to_string(r.id), x + 61, y + 42, 24, TEXT_COLOR, true);
    drawText(r.from, x + 118, y + 20, 25, TEXT_COLOR, true);
    float arrowX = x + 118 + textWidth(r.from, 25, true) + 14;
    drawArrow(arrowX, y + 36);
    drawText(r.to, arrowX + 48, y + 20, 25, TEXT_COLOR, true);
    drawText("Departure " + r.time + "     Bus " + r.busNo + "     Capacity " + to_string(r.seats),
        x + 118, y + 62, 17, MUTED);
    drawText(money(r.fare), x + 30, y + 104, 20, LIGHT_ORANGE, true);
    roundRect(x + 118, y + 108, 280, 12, 6, sf::Color(0, 0, 0, 90), sf::Color(0, 0, 0, 90));
    if (freeSeats > 0)
        roundRect(x + 118, y + 108, 280.f * freeSeats / SEATS_PER_BUS, 12, 6, sf::Color(70, 210, 120), SEAT_GREEN);
    drawText(to_string(freeSeats) + " of 40 seats free", x + 412, y + 102, 16, TEXT_COLOR);
    bool full = (freeSeats == 0);                                                     // BR7
    if (button(makeButton(x + 555, y + 42, 150, 56, full ? "FULL" : "Select Seats", !full), STYLE_ORANGE)) {
        currentRoute = i;
        selCount = 0;
        passengerType = GENERAL;
        isStudent = users[currentUser].student;     // discount comes from the account
        goTo(SEATMAP);
    }
}

// SCREEN 6: Routes and bus information (FR3)
void drawRoutesScreen() {
    drawHeader(false);
    screenTitle("Routes & Bus Information", "Choose a route to open its seat map. Fares are per seat.");
    for (int i = 0; i < routeCount; i++)
        routeCard(i, 60 + (i % 2) * 750, 200 + (i / 2) * 160);
}

// One seat drawn as a raised 3D seat with a headrest
void drawSeat(float x, float y, sf::Color color, string label, bool hover) {
    float lift = hover ? 3.f : 0.f;
    roundRect(x + 2, y + 8, 66, 60, 12, SHADOW, SHADOW);
    roundRect(x, y + 5, 66, 60, 12, darker(color, 0.55f), darker(color, 0.4f));
    roundRect(x, y - lift, 66, 60, 12, lighter(color), color);
    roundRect(x + 48, y - lift + 6, 12, 48, 5, sf::Color(255, 255, 255, 80), sf::Color(255, 255, 255, 25));
    sf::Color textColor = (color == SEAT_YELLOW) ? sf::Color(60, 30, 10) : TEXT_COLOR;
    drawCentered(label, x + 28, y - lift + 17, 19, textColor, true);
}

// Returns the colour of a seat: yellow = selected, red = booked, green = free
sf::Color seatColor(int row, int col) {
    if (findSelected(row, col) != -1) return SEAT_YELLOW;
    if (!isSeatFree(currentRoute, row, col)) return SEAT_RED;
    return SEAT_GREEN;
}

// Top view of the bus body, driver area and reserved rows
void drawSeatBusBody() {
    softShadow(60, 205, 1020, 440, 44);
    roundRect(58, 203, 1024, 444, 46, sf::Color(255, 255, 255, 60), sf::Color(255, 255, 255, 12));
    roundRect(60, 205, 1020, 440, 44, sf::Color(92, 30, 96), sf::Color(52, 16, 58));
    roundRect(80, 225, 980, 400, 32, sf::Color(36, 12, 44), sf::Color(26, 8, 32));
    roundRect(64, 250, 16, 350, 8, GLASS_TOP, GLASS_BOTTOM);                       // windscreen
    sf::CircleShape wheel(20);
    wheel.setPosition(126, 262);
    wheel.setFillColor(sf::Color::Transparent);
    wheel.setOutlineColor(MUTED);
    wheel.setOutlineThickness(4);
    target->draw(wheel);
    roundRect(124, 312, 48, 44, 10, sf::Color(90, 80, 100), sf::Color(60, 52, 70)); // driver seat
    drawText("DRIVER", 118, 364, 13, MUTED, true);
    gradientRect(100, 621, 90, 6, LIGHT_ORANGE, ORANGE);                            // door
    drawText("DOOR", 124, 600, 13, LIGHT_ORANGE, true);
    roundRect(213, 236, 174, 380, 16, sf::Color(150, 70, 220, 80), sf::Color(150, 70, 220, 40));
    drawCentered("WOMEN & CHILDREN", 300, 180, 15, sf::Color(205, 160, 245), true);
}

// FR4: draws the 10 x 4 seat map and handles seat clicks
void showSeatMap() {
    drawSeatBusBody();
    for (int row = 0; row < ROWS; row++) {
        float x = 225 + row * 84;
        drawCentered(to_string(row + 1), x + 33, 416, 16, MUTED, true);   // row number in the aisle
        for (int col = 0; col < COLS; col++) {
            float y = 252 + col * 78 + (col >= 2 ? 52 : 0);               // aisle between B and C
            bool hover = mouseInside(x, y, 66, 60) && isSeatFree(currentRoute, row, col);
            drawSeat(x, y, seatColor(row, col), seatLabel(row, col), hover);
            if (clicked && clickX >= x && clickX <= x + 66 && clickY >= y && clickY <= y + 60)
                clickSeat(row, col);
        }
    }
}

// One colour box with its meaning
void legendItem(float x, float y, sf::Color color, string text) {
    roundRect(x, y, 26, 26, 7, lighter(color), color);
    drawText(text, x + 36, y + 2, 17, MUTED);
}

// Right panel of the seat screen: passenger type, student option and fare
void drawSeatSummary(Route r) {
    panel(1110, 110, 430, 715);
    drawText("Booking Summary", 1140, 132, 26, TEXT_COLOR, true);
    drawText("Passenger type (BR5)", 1140, 182, 16, MUTED);
    string names[3] = { "General", "Woman", "Child" };
    for (int t = 0; t < 3; t++) {
        bool active = (passengerType == t);
        if (button(makeButton(1140 + t * 128, 208, 118, 44, names[t]), active ? STYLE_ORANGE : STYLE_DARK))
            setPassengerType((PassengerType)t);
    }
    drawText("Fare type (from your account)", 1140, 274, 16, MUTED);
    if (isStudent) chip("STUDENT  -  20% DISCOUNT", 1140, 302, ORANGE, DEEP_RED);
    else chip("REGULAR FARE", 1140, 302, PURPLE, DARK_PURPLE);
    divider(1140, 372, 370);
    drawText("Selected seats (" + to_string(selCount) + " of 4)", 1140, 386, 16, MUTED);
    drawText(selectedText(), 1140, 410, 24, SEAT_YELLOW, true);
    double subtotal = r.fare * selCount;
    double total = calculateFare(currentRoute, selCount, isStudent);
    summaryRow("Fare per seat", money(r.fare), 1140, 1510, 462);
    summaryRow("Subtotal", money(subtotal), 1140, 1510, 494);
    summaryRow("Student discount", "- " + money(subtotal - total), 1140, 1510, 526);
    divider(1140, 562, 370);
    drawText("Total", 1140, 578, 22, MUTED, true);
    drawRight(money(total), 1510, 570, 34, LIGHT_ORANGE, true);
    if (button(makeButton(1140, 650, 370, 58, "Continue"), STYLE_ORANGE, true))
        if (selectionIsValid()) goTo(CONFIRM);
    if (button(makeButton(1140, 730, 370, 50, "Clear Selection"), STYLE_DARK)) selCount = 0;
}

// SCREEN 7: Seat selection
void drawSeatScreen() {
    drawHeader(false);
    Route r = routes[currentRoute];
    screenTitle("Select Your Seats", "R" + to_string(r.id) + "  " + r.from + " to " + r.to +
        "     Bus " + r.busNo + "     Departs " + r.time);
    showSeatMap();
    legendItem(70, 680, SEAT_GREEN, "Available");
    legendItem(230, 680, SEAT_RED, "Booked");
    legendItem(370, 680, SEAT_YELLOW, "Selected");
    legendItem(520, 680, sf::Color(150, 70, 220), "Rows 1-2: women & children");
    drawText("Click a green seat to select it. Click it again to remove it.", 70, 730, 17, MUTED);
    drawSeatSummary(r);
}

// Small label with a value under it (used on the confirmation screen)
void detailItem(string label, string value, float x, float y) {
    drawText(label, x, y, 15, MUTED);
    drawText(value, x, y + 22, 21, TEXT_COLOR, true);
}

// SCREEN 8: Booking confirmation - check everything before booking
void drawConfirmScreen() {
    drawHeader(false);
    Route r = routes[currentRoute];
    panel(330, 120, 940, 690);
    roundRect(330, 120, 940, 110, 18, DEEP_RED, sf::Color(96, 32, 140));
    gradientRect(330, 200, 940, 30, mix(DEEP_RED, sf::Color(96, 32, 140), 0.73f), sf::Color(96, 32, 140));
    drawText("Confirm Your Booking", 370, 142, 34, TEXT_COLOR, true);
    drawText("Please check the details before you confirm.", 372, 186, 18, sf::Color(240, 210, 230));
    detailItem("PASSENGER", users[currentUser].name, 370, 260);
    detailItem("ROUTE", r.from + " to " + r.to, 370, 322);
    detailItem("BUS NUMBER", r.busNo, 370, 384);
    detailItem("DEPARTURE", r.time, 370, 446);
    detailItem("TRAVEL DATE", todayDate(), 370, 508);
    detailItem("PASSENGER TYPE", typeName(passengerType) + (isStudent ? " (Student)" : ""), 370, 570);
    double subtotal = r.fare * selCount;
    double total = calculateFare(currentRoute, selCount, isStudent);
    summaryRow("Seats", selectedText(), 820, 1230, 266, SEAT_YELLOW);
    summaryRow("Fare per seat", money(r.fare), 820, 1230, 310);
    summaryRow("Number of seats", to_string(selCount), 820, 1230, 354);
    summaryRow("Subtotal", money(subtotal), 820, 1230, 398);
    summaryRow("Student discount (20%)", "- " + money(subtotal - total), 820, 1230, 442);
    roundRect(820, 500, 410, 110, 16, sf::Color(252, 156, 54), sf::Color(190, 60, 30));
    drawText("TOTAL PAYABLE", 846, 518, 16, sf::Color(255, 236, 220), true);
    drawText(money(total), 846, 542, 42, TEXT_COLOR, true);
    drawText("Cancellation refund: 80% of the fare.", 820, 630, 16, MUTED);
    if (button(makeButton(370, 720, 320, 60, "Confirm Booking"), STYLE_ORANGE, true)) reserveSeats();
    if (button(makeButton(710, 720, 260, 60, "Back to Seats"), STYLE_DARK)) goTo(SEATMAP);
}

// Barcode made from the digits of the ticket number (only for looks)
void drawBarcode(int ticketNo, float x, float y) {
    float bx = x;
    for (int i = 0; bx < x + 250; i++) {
        int w = 1 + (ticketNo * (i + 3) + i * 7) % 4;
        if (i % 2 == 0) gradientRect(bx, y, (float)w, 80, TEXT_COLOR, TEXT_COLOR);
        bx += w + 1;
    }
    drawCentered(to_string(ticketNo), x + 125, y + 86, 16, MUTED);
}

// Rotated stamp that shows the ticket status
void drawStamp(string status, float x, float y) {
    sf::Color color = (status == "Active") ? sf::Color(90, 220, 140) : sf::Color(255, 90, 100);
    string text = (status == "Active") ? "CONFIRMED" : "CANCELLED";
    sf::RectangleShape box(V(170, 46));
    box.setPosition(x, y);
    box.setRotation(-10);
    box.setFillColor(sf::Color::Transparent);
    box.setOutlineColor(color);
    box.setOutlineThickness(3);
    target->draw(box);
    sf::Text t(text, font, 22);
    t.setStyle(sf::Text::Bold);
    t.setFillColor(color);
    t.setPosition(x + 18, y + 8);
    t.setRotation(-10);
    target->draw(t);
}

// Left (main) part of the digital ticket
void drawTicketMain(Booking b, int r, string passengerName) {
    roundRect(200, 150, 880, 100, 22, DEEP_RED, sf::Color(124, 30, 120));
    gradientRect(200, 200, 880, 50, mix(DEEP_RED, sf::Color(124, 30, 120), 0.5f), sf::Color(124, 30, 120));
    drawText("METRO BUS  |  DIGITAL TICKET", 240, 168, 26, TEXT_COLOR, true);
    drawText("Online Metro Bus Seat Reservation System", 242, 206, 16, sf::Color(250, 214, 230));
    drawText("FROM", 240, 268, 15, MUTED);
    drawText(r != -1 ? routes[r].from : "-", 240, 290, 32, TEXT_COLOR, true);
    drawArrow(560, 312);
    drawText("TO", 640, 268, 15, MUTED);
    drawText(r != -1 ? routes[r].to : "-", 640, 290, 32, TEXT_COLOR, true);
    divider(240, 350, 800);
    detailItem("PASSENGER", passengerName, 240, 370);
    detailItem("BUS NO", r != -1 ? routes[r].busNo : "-", 480, 370);
    detailItem("DEPARTURE", r != -1 ? routes[r].time : "-", 660, 370);
    detailItem("DATE", b.date, 850, 370);
    detailItem("SEATS", niceSeats(b.seatLabels), 240, 450);
    detailItem("NO. OF SEATS", to_string(b.seatCount), 480, 450);
    detailItem("FARE TYPE", b.fareType, 660, 450);
    drawText("TOTAL FARE", 850, 450, 15, MUTED);
    drawText(money(b.total), 850, 470, 26, LIGHT_ORANGE, true);
    if (b.status == "Cancelled")
        drawText("Refunded (80%): " + money(b.total * REFUND_RATE), 240, 540, 19, sf::Color(255, 120, 130), true);
    else
        drawText("Show this ticket when boarding. Cancellation refund: 80%.", 240, 540, 17, MUTED);
    drawStamp(b.status, 870, 535);
}

// Right part (stub) of the ticket and the perforation line
void drawTicketStub(Booking b) {
    roundRect(1080, 150, 320, 100, 22, PURPLE, DARK_PURPLE);
    gradientRect(1080, 200, 320, 50, mix(PURPLE, DARK_PURPLE, 0.5f), DARK_PURPLE);
    gradientRect(1080, 150, 30, 60, PURPLE, mix(PURPLE, DARK_PURPLE, 0.6f));
    drawText("BOARDING PASS", 1112, 182, 22, TEXT_COLOR, true);
    for (float y = 160; y < 600; y += 22)                                  // perforation
        gradientRect(1078, y, 3, 12, sf::Color(255, 255, 255, 70), sf::Color(255, 255, 255, 70));
    circle(1080, 150, 18, mix(BG_TOP, BG_BOTTOM, 0.17f));
    circle(1080, 610, 18, mix(BG_TOP, BG_BOTTOM, 0.68f));
    drawText("TICKET NO", 1112, 272, 15, MUTED);
    drawText("#" + to_string(b.ticketNo), 1112, 292, 40, LIGHT_ORANGE, true);
    detailItem("SEAT(S)", niceSeats(b.seatLabels), 1112, 356);
    drawBarcode(b.ticketNo, 1112, 440);
}

// SCREEN 9: Digital ticket (FR11)
void drawTicketScreen() {
    drawHeader(false);
    if (currentTicket < 0 || currentTicket >= bookingCount) {
        goTo(PASSENGER_HOME);
        return;
    }
    Booking b = bookings[currentTicket];
    int u = findUserById(b.passengerId);
    softShadow(200, 150, 1200, 460, 22);
    roundRect(200, 150, 1200, 460, 22, sf::Color(62, 24, 72), sf::Color(36, 12, 44));
    drawTicketMain(b, findRouteById(b.routeId), u != -1 ? users[u].name : "Deleted user");
    drawTicketStub(b);
    if (button(makeButton(400, 660, 250, 58, "Print Ticket"), STYLE_ORANGE)) printTicket(currentTicket);
    if (button(makeButton(675, 660, 250, 58, "My Dashboard"), STYLE_PURPLE)) goTo(PASSENGER_HOME);
    if (button(makeButton(950, 660, 250, 58, "Book Another"), STYLE_DARK)) goTo(ROUTES);
}

// List of active tickets on the cancel screen. Clicking one fills the text box.
void drawActiveTicketList() {
    panel(710, 200, 830, 610);
    drawText("Your Active Tickets", 740, 222, 22, TEXT_COLOR, true);
    drawText("Click a ticket to copy its number.", 740, 254, 16, MUTED);
    int shown = 0;
    for (int i = bookingCount - 1; i >= 0 && shown < 8; i--) {
        Booking b = bookings[i];
        if (b.passengerId != users[currentUser].id || b.status != "Active") continue;
        float y = 296 + shown * 62;
        bool hover = mouseInside(740, y, 770, 52);
        roundRect(740, y, 770, 52, 12, sf::Color(255, 255, 255, hover ? 40 : 16), sf::Color(255, 255, 255, 6));
        drawText("#" + to_string(b.ticketNo), 760, y + 13, 20, LIGHT_ORANGE, true);
        drawText(routeName(b.routeId), 870, y + 15, 17, TEXT_COLOR);
        drawText(niceSeats(b.seatLabels), 1180, y + 15, 17, MUTED);
        drawRight(money(b.total), 1490, y + 14, 18, TEXT_COLOR, true);
        if (clicked && clickX >= 740 && clickX <= 1510 && clickY >= y && clickY <= y + 52)
            field[0] = to_string(b.ticketNo);
        shown++;
    }
    if (shown == 0) drawText("You have no active tickets.", 740, 300, 19, MUTED);
}

// SCREEN 10: Booking cancellation by ticket number (FR8)
void drawCancelScreen() {
    drawHeader(false);
    screenTitle("Cancel a Booking", "Enter your ticket number. 80% of the fare will be returned.");
    panel(60, 200, 620, 610);
    drawText("Ticket Details", 90, 222, 22, TEXT_COLOR, true);
    inputBox("Ticket Number", 0, 90, 300, 560, false, "e.g. 5001");
    if (button(makeButton(90, 380, 560, 58, "Cancel Booking"), STYLE_RED, true)) tryCancel();
    roundRect(90, 470, 560, 150, 14, sf::Color(118, 50, 176, 90), sf::Color(118, 50, 176, 40));
    drawText("Refund Policy (BR6)", 112, 486, 19, LIGHT_ORANGE, true);
    drawText("-  80% of the fare is returned to you", 112, 520, 17, TEXT_COLOR);
    drawText("-  20% is kept by the metro service", 112, 548, 17, TEXT_COLOR);
    drawText("-  Your seats become free again", 112, 576, 17, TEXT_COLOR);
    if (lastCancelled != -1) {
        Booking b = bookings[lastCancelled];
        roundRect(90, 645, 560, 140, 14, sf::Color(246, 132, 34, 70), sf::Color(178, 26, 50, 60));
        drawText("Ticket #" + to_string(b.ticketNo) + " cancelled", 112, 662, 21, TEXT_COLOR, true);
        drawText("Seats " + niceSeats(b.seatLabels) + " are free again.", 112, 696, 17, MUTED);
        drawText("Paid " + money(b.total) + "   ->   Refund " + money(b.total * REFUND_RATE),
            112, 730, 19, LIGHT_ORANGE, true);
    }
    drawActiveTicketList();
}

// One row of the route table on the admin dashboard (click to edit)
void adminRouteRow(int i, float y) {
    Route r = routes[i];
    bool selected = (adminSelectedRoute == i);
    bool hover = mouseInside(80, y, 860, 42);
    sf::Color top = selected ? sf::Color(246, 132, 34, 120) : sf::Color(255, 255, 255, hover ? 34 : 12);
    roundRect(80, y, 860, 42, 10, top, sf::Color(255, 255, 255, 6));
    drawText("R" + to_string(r.id), 100, y + 10, 18, LIGHT_ORANGE, true);
    drawText(r.from + " to " + r.to, 170, y + 10, 18, TEXT_COLOR);
    drawText(r.time, 520, y + 10, 18, TEXT_COLOR);
    drawText(r.busNo, 620, y + 10, 18, TEXT_COLOR);
    drawText(money(r.fare), 740, y + 10, 18, TEXT_COLOR);
    drawText(to_string(countFreeSeats(i)), 860, y + 10, 18, TEXT_COLOR);
    if (clicked && clickX >= 80 && clickX <= 940 && clickY >= y && clickY <= y + 42)
        selectRouteForEdit(i);
}

// Form for changing or adding a route (FR12)
void drawRouteForm() {
    panel(990, 340, 550, 470);
    drawText(adminSelectedRoute == -1 ? "Add a Route" : "Edit Route R" + to_string(routes[adminSelectedRoute].id),
        1020, 360, 22, TEXT_COLOR, true);
    inputBox("From", 0, 1020, 432, 235, false, "e.g. Saddar");
    inputBox("To", 1, 1275, 432, 235, false, "e.g. Faizabad");
    inputBox("Departure (HH:MM)", 2, 1020, 528, 235, false, "08:30");
    inputBox("Bus No", 3, 1275, 528, 235, false, "MB-106");
    inputBox("Fare (Rs)", 4, 1020, 624, 235, false, "30");
    drawText("Seats per bus: 40", 1275, 630, 18, MUTED, true);
    drawText("(fixed 10 x 4 layout)", 1275, 654, 15, MUTED);
    if (button(makeButton(1020, 700, 235, 52, "Update Route"), STYLE_ORANGE)) updateRoute();
    if (button(makeButton(1275, 700, 235, 52, "Add New Route"), STYLE_PURPLE)) addRoute();
    if (button(makeButton(1020, 764, 490, 34, "Clear Form"), STYLE_DARK)) goTo(ADMIN_HOME);
}

// SCREEN 11: Administrator dashboard - statistics and route management
void drawAdminHome() {
    drawHeader(true);
    screenTitle("Administrator Dashboard", "Manage routes, timings and fares. Click a route to edit it.");
    statTile(60, 200, 350, 112, "Total Routes", to_string(routeCount), ORANGE);
    statTile(436, 200, 350, 112, "Registered Passengers", to_string(userCount), PURPLE);
    statTile(812, 200, 350, 112, "Active Bookings", to_string(countStatus("Active")), DEEP_RED);
    statTile(1188, 200, 352, 112, "Total Revenue", money(revenue()), LIGHT_ORANGE);
    panel(60, 340, 900, 470);
    drawText("Manage Routes", 90, 360, 22, TEXT_COLOR, true);
    string head[6] = { "ID", "Route", "Time", "Bus No", "Fare", "Free" };
    float headX[6] = { 100, 170, 520, 620, 740, 860 };
    for (int c = 0; c < 6; c++) drawText(head[c], headX[c], 404, 15, MUTED, true);
    for (int i = 0; i < routeCount; i++) adminRouteRow(i, 432 + i * 46);
    drawRouteForm();
}

// One 3D bar of the bar chart (front, top and side faces)
void bar3D(float x, float baseY, float w, float h) {
    float d = 12;                                                   // depth of the bar
    quad(V(x + w, baseY - h), V(x + w + d, baseY - h - d), V(x + w + d, baseY - d), V(x + w, baseY),
        darker(DEEP_RED, 0.7f), darker(DEEP_RED, 0.7f), darker(MAROON, 0.7f), darker(MAROON, 0.7f));
    quad(V(x, baseY - h), V(x + d, baseY - h - d), V(x + w + d, baseY - h - d), V(x + w, baseY - h),
        LIGHT_ORANGE, LIGHT_ORANGE, LIGHT_ORANGE, LIGHT_ORANGE);
    gradientRect(x, baseY - h, w, h, ORANGE, DEEP_RED);
}

// FR13: bar chart of booked seats per route
void drawBookingChart() {
    panel(60, 280, 760, 280);
    drawText("Seats Booked per Route", 90, 298, 20, TEXT_COLOR, true);
    for (int g = 10; g <= 40; g += 10) {                       // grid lines: 10, 20, 30, 40 seats
        float gy = 520 - 4 - 150.f * g / SEATS_PER_BUS;
        gradientRect(120, gy, 670, 1, sf::Color(255, 255, 255, 25), sf::Color(255, 255, 255, 5), true);
        drawRight(to_string(g), 110, gy - 10, 14, MUTED);
    }
    divider(90, 520, 700);
    for (int i = 0; i < routeCount; i++) {
        float x = 120 + i * 84;
        int booked = SEATS_PER_BUS - countFreeSeats(i);
        float h = 4 + 150.f * booked / SEATS_PER_BUS;
        bar3D(x, 520, 44, h);
        drawCentered(to_string(booked), x + 22, 520 - h - 40, 17, TEXT_COLOR, true);
        drawCentered("R" + to_string(routes[i].id), x + 22, 526, 16, MUTED, true);
    }
}

// FR13: revenue table per route
void drawRevenueTable() {
    panel(850, 280, 690, 280);
    drawText("Revenue by Route", 880, 298, 20, TEXT_COLOR, true);
    string head[4] = { "Route", "Bookings", "Seats", "Revenue" };
    float headX[4] = { 880, 1040, 1180, 1300 };
    for (int c = 0; c < 4; c++) drawText(head[c], headX[c], 334, 15, MUTED, true);
    for (int i = 0; i < routeCount; i++) {
        float y = 358 + i * 24;
        drawText("R" + to_string(routes[i].id) + "  " + routes[i].busNo, 880, y, 16, TEXT_COLOR);
        drawText(to_string(activeBookingsOfRoute(routes[i].id)), 1040, y, 16, TEXT_COLOR);
        drawText(to_string(SEATS_PER_BUS - countFreeSeats(i)), 1180, y, 16, TEXT_COLOR);
        drawText(money(revenue(routes[i].id)), 1300, y, 16, LIGHT_ORANGE, true);
    }
}

// FR13 + FR14: table of all bookings with a search box
void drawAllBookings() {
    panel(60, 580, 1480, 300);
    drawText("All Bookings", 90, 598, 20, TEXT_COLOR, true);
    inputBox("", 0, 1150, 592, 360, false, "Search ticket no. or name");
    string head[6] = { "Ticket", "Passenger", "Route", "Seats", "Fare", "Status" };
    float headX[6] = { 90, 220, 520, 900, 1060, 1220 };
    for (int c = 0; c < 6; c++) drawText(head[c], headX[c], 658, 15, MUTED, true);
    int shown = 0;
    for (int i = bookingCount - 1; i >= 0 && shown < 5; i--) {
        Booking b = bookings[i];
        if (!matchesSearch(b, field[0])) continue;
        float y = 686 + shown * 38;
        int u = findUserById(b.passengerId);
        drawText("#" + to_string(b.ticketNo), 90, y + 6, 17, LIGHT_ORANGE, true);
        drawText(u != -1 ? users[u].name : "Deleted user", 220, y + 6, 17, u != -1 ? TEXT_COLOR : MUTED);
        drawText(routeName(b.routeId), 520, y + 6, 17, TEXT_COLOR);
        drawText(niceSeats(b.seatLabels), 900, y + 6, 17, MUTED);
        drawText(money(b.total), 1060, y + 6, 17, TEXT_COLOR);
        statusPill(b.status, 1220, y);
        shown++;
    }
    if (shown == 0) drawText("No bookings found.", 90, 692, 18, MUTED);
}

// SCREEN 12: Booking and revenue report (FR13)
void drawReportScreen() {
    drawHeader(true);
    screenTitle("Booking & Revenue Report", "Revenue = active fares + 20% kept from cancelled bookings.");
    statTile(60, 186, 350, 80, "Active Bookings", to_string(countStatus("Active")), ORANGE);
    statTile(436, 186, 350, 80, "Cancelled Bookings", to_string(countStatus("Cancelled")), PURPLE);
    statTile(812, 186, 350, 80, "Refunds Given", money(totalRefunds()), DEEP_RED);
    statTile(1188, 186, 352, 80, "Total Revenue", money(revenue()), LIGHT_ORANGE);
    drawBookingChart();
    drawRevenueTable();
    drawAllBookings();
}

// One row of the passenger table with a two-click Delete button
void userRow(int i, float y) {
    Passenger p = users[i];
    roundRect(80, y, 1440, 48, 10, sf::Color(255, 255, 255, 16), sf::Color(255, 255, 255, 6));
    drawText(to_string(p.id), 100, y + 13, 18, LIGHT_ORANGE, true);
    drawText(p.name, 220, y + 13, 18, TEXT_COLOR);
    drawText(p.username, 560, y + 13, 18, TEXT_COLOR);
    if (p.student) chip("STUDENT", 820, y + 6, ORANGE, DEEP_RED);
    else chip("REGULAR", 820, y + 6, PURPLE, DARK_PURPLE);
    drawText(to_string(activeBookingsOfUser(p.id)), 1060, y + 13, 18, TEXT_COLOR);
    bool waiting = (pendingDelete == i);
    if (waiting) drawRight("Click again to delete", 1250, y + 15, 15, LIGHT_ORANGE, true);
    if (button(makeButton(1270, y + 5, 230, 38, waiting ? "Confirm Delete" : "Delete"),
        waiting ? STYLE_ORANGE : STYLE_RED)) {
        if (waiting) deleteUser(i);
        else pendingDelete = i;
    }
}

// SCREEN 13: Admin - view, search and delete passenger accounts (8 per page)
void drawUsersScreen() {
    drawHeader(true);
    screenTitle("Manage Passengers", "Passengers: " + to_string(userCount) + "    Students: " + to_string(countStudents()) +
        "    Deleting an account also cancels its active bookings.");
    panel(60, 200, 1480, 620);
    drawText("Passenger Accounts", 90, 222, 22, TEXT_COLOR, true);
    inputBox("", 0, 1150, 214, 360, false, "Search name, username or ID");
    string head[6] = { "ID", "Name", "Username", "Type", "Active Bookings", "Action" };
    float headX[6] = { 100, 220, 560, 820, 1060, 1270 };
    for (int c = 0; c < 6; c++) drawText(head[c], headX[c], 286, 15, MUTED, true);

    int match[MAX_USERS], matchCount = 0;                      // users that match the search
    for (int i = 0; i < userCount; i++)
        if (userMatches(users[i], field[0])) match[matchCount++] = i;
    int pages = (matchCount + 7) / 8;
    if (pages == 0) pages = 1;
    if (userPage >= pages) userPage = pages - 1;
    for (int k = userPage * 8; k < matchCount && k < userPage * 8 + 8; k++)
        userRow(match[k], 316 + (k - userPage * 8) * 54);
    if (matchCount == 0) drawText("No passengers found.", 100, 330, 19, MUTED);

    if (button(makeButton(90, 760, 160, 44, "< Previous", userPage > 0), STYLE_DARK)) { userPage--; pendingDelete = -1; }
    drawCentered("Page " + to_string(userPage + 1) + " of " + to_string(pages), 360, 770, 18, TEXT_COLOR, true);
    if (button(makeButton(470, 760, 160, 44, "Next >", userPage < pages - 1), STYLE_DARK)) { userPage++; pendingDelete = -1; }
}

// Draws the screen that is open now (switch on the screen state)
void drawScreen() {
    boxCount = 0;
    switch (screen) {
    case MAIN:           drawMainScreen(); break;
    case REGISTER:       drawRegisterScreen(); break;
    case LOGIN:          drawLoginScreen(); break;
    case ADMIN_LOGIN:    drawAdminLoginScreen(); break;
    case PASSENGER_HOME: drawPassengerHome(); break;
    case ROUTES:         drawRoutesScreen(); break;
    case SEATMAP:        drawSeatScreen(); break;
    case CONFIRM:        drawConfirmScreen(); break;
    case TICKET:         drawTicketScreen(); break;
    case CANCEL:         drawCancelScreen(); break;
    case ADMIN_HOME:     drawAdminHome(); break;
    case REPORT:         drawReportScreen(); break;
    case USERS:          drawUsersScreen(); break;
    }
    lastBoxCount = boxCount;
}

// Shows the message box at the bottom of the window
void drawMessage() {
    if (messageTimer <= 0) return;
    messageTimer--;
    float w = textWidth(message, 19) + 90, x = (VIEW_W - w) / 2, y = 834;
    sf::Color top = messageOk ? sf::Color(128, 56, 186) : sf::Color(214, 40, 60);
    sf::Color bottom = messageOk ? DARK_PURPLE : MAROON;
    softShadow(x, y, w, 52, 26);
    roundRect(x, y, w, 52, 26, top, bottom);
    circle(x + 30, y + 26, 13, messageOk ? LIGHT_ORANGE : TEXT_COLOR);
    drawCentered(messageOk ? "i" : "!", x + 30, y + 13, 19, messageOk ? DARK_PURPLE : MAROON, true);
    drawText(message, x + 56, y + 13, 19, TEXT_COLOR);
}

// Dark layer that fades out after a screen change (simple transition)
void drawFade() {
    if (fadeAlpha <= 0) return;
    gradientRect(0, 0, VIEW_W, VIEW_H, sf::Color(10, 2, 14, (sf::Uint8)fadeAlpha),
        sf::Color(10, 2, 14, (sf::Uint8)fadeAlpha));
    fadeAlpha -= 20;
}

// =====================================================================
// 10. MAIN LOOP
// =====================================================================

// Keeps the 1600 x 900 design visible and centred in any window size
void updateView(unsigned int width, unsigned int height) {
    float windowRatio = (float)width / height, viewRatio = VIEW_W / VIEW_H;
    float sizeX = 1, sizeY = 1, posX = 0, posY = 0;
    if (windowRatio > viewRatio) {           // window is wider: bars left and right
        sizeX = viewRatio / windowRatio;
        posX = (1 - sizeX) / 2;
    }
    else {                                 // window is taller: bars top and bottom
        sizeY = windowRatio / viewRatio;
        posY = (1 - sizeY) / 2;
    }
    sf::View view(sf::FloatRect(0, 0, VIEW_W, VIEW_H));
    view.setViewport(sf::FloatRect(posX, posY, sizeX, sizeY));
    window.setView(view);
}

// FR16: adds a typed character to a text box (pass by reference)
void readTextBox(string& input, unsigned int c) {
    if (c == 8) {                                            // Backspace
        if (!input.empty()) input.erase(input.size() - 1);
    }
    else if (c == 9) {                                     // Tab: next text box
        if (lastBoxCount > 0) focus = (focus + 1) % lastBoxCount;
    }
    else if (c == 13) {                                    // Enter
        enterPressed = true;
    }
    else if (c >= 32 && c < 127 && c != ',' && c != ';' && input.size() < 24) {
        input += (char)c;                                    // commas are not allowed (file separator)
    }
}

// Reads all window events: close, resize, mouse click and typed keys
void handleEvents() {
    clicked = false;
    enterPressed = false;
    sf::Event e;
    while (window.pollEvent(e)) {
        if (e.type == sf::Event::Closed)
            window.close();
        else if (e.type == sf::Event::Resized)
            updateView(e.size.width, e.size.height);
        else if (e.type == sf::Event::MouseButtonPressed && e.mouseButton.button == sf::Mouse::Left) {
            sf::Vector2f p = window.mapPixelToCoords(sf::Vector2i(e.mouseButton.x, e.mouseButton.y));
            clicked = true;
            clickX = p.x;
            clickY = p.y;
        }
        else if (e.type == sf::Event::TextEntered)
            readTextBox(field[focus], e.text.unicode);
    }
    sf::Vector2f m = window.mapPixelToCoords(sf::Mouse::getPosition(window));
    mouseX = m.x;
    mouseY = m.y;
}

// Opens the window (large but not fullscreen), loads the font and the bus picture
bool setupWindow() {
    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    unsigned int w = desktop.width * 92 / 100, h = desktop.height * 86 / 100;
    window.create(sf::VideoMode(w, h), "Online Metro Bus Seat Reservation System", sf::Style::Default);
    window.setPosition(sf::Vector2i((desktop.width - w) / 2, (desktop.height - h) / 3));
    window.setFramerateLimit(60);
    updateView(w, h);
    if (!font.loadFromFile("Assets/arial.ttf") && !font.loadFromFile("arial.ttf") &&
        !font.loadFromFile("C:/Windows/Fonts/arial.ttf"))
        return false;
    buildBusTexture();
    return true;
}

// Changes to the next screen after a frame is finished
void applyScreenChange() {
    frameCounter++;
    if (nextScreen == screen) return;
    screen = nextScreen;
    fadeAlpha = 160;
    if (screen == MAIN) currentUser = -1;     // logout
}

int main() {
    bookings = new Booking[MAX_BOOKINGS];      // dynamic memory for bookings
    loadAllData();
    if (!setupWindow()) {
        delete[] bookings;
        return 1;                              // font file not found
    }
    while (window.isOpen()) {
        handleEvents();
        window.clear(sf::Color(12, 4, 16));
        drawBackground();
        drawScreen();
        drawMessage();
        drawFade();
        window.display();
        applyScreenChange();
    }
    delete busTexture;                         // free the dynamic memory
    delete[] bookings;
    return 0;
}

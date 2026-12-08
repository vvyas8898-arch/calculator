#include <winsock2.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cmath>
using namespace std;

const int PORT = 8080;

struct Calculator {
    string current = "0";
    string previous = "";
    string op = "";
    bool justCalculated = false;
    string history = "";
};

string calculate(double num1, string op, double num2) {
    double answer;

    if (op == "add")      answer = num1 + num2;
    else if (op == "sub") answer = num1 - num2;
    else if (op == "mul") answer = num1 * num2;
    else if (op == "div") {
        if (num2 == 0) return "Error";
        answer = num1 / num2;
    }
    else if (op == "mod") {
        if ( num2 == 0) return "Error";
        answer = fmod(num1, num2);
    }
    else return "Error";

    ostringstream out;
    out.precision(12);
    out << answer;
    return out.str();
}

string calculateText(string a, string op, string b) {
    char *endA, *endB;
    double num1 = strtod(a.c_str(), &endA);
    double num2 = strtod(a.c_str(), &endB);
    if (a.empty() || b.empty() || *endA != '\0' || *endB != '\0') return "Error";
    return calculate(num1, op, num2);
}

string symbol(string op) {
    if (op == "add") return "+";
    if (op == "sub") return "-";
    if (op == "mul") return "x";
    if (op == "div") return "÷";
    if (op == "mod") return "%";
    return "";
}

bool isOperator(string key) {
    return key == "add" || key == "sub" || key == "mul" || key == "div" || key == "mod";
}

void pressKey(Calculator &c, string key) {
    bool error = (c.current == "Error");

    if (key == "ac") {
        c = Calculator();
    }
    else if (key == "del") {
        if (c.justCalculated || error) c = Calculator();
        else if (c.current.size() > 1) c.current.pop_back();
        else c.current = "0";
        if (c.current == "-") c.current = "0";
    }
    else if (key == "dot" || (key.size() == 1 && isdigit(key[0]))) {
        if (c.justCalculated || error) { c.current = "0"; c.justCalculated = false; }
        string n = (key == "dot") ? "." : key;
        if (n == "." && c.current.find('.') != string::npos) return;
        if (c.current == "0" && n != ".") c.current = n;
        else if (c.current.size() < 14) c.current += n;
    }
    else if (isOperator(key)) {
        if (error) return;
        if (c.previous != "" && c.op != "" && !c.justCalculated) {
            c.current = calculateText(c.previous, c.op, c.current);
            if (c.current == "Error") { c.previous = ""; c.op = ""; return; }
        }
        c.previous = c.current;
        c.op = key;
        c.current = "0";
        c.justCalculated = false;
    }
    else if (key == "eq") {
        if (c.previous == "" || c.op == "") return;
        c.history = c.previous + " " + symbol(c.op) + " " + c.current + " =";
        c.current = calculateText(c.previous, c.op, c.current);
        c.previous = "";
        c.op = "";
        c.justCalculated = true;
    }
}

string urlDecode(string text) {
    string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '+') out += ' ';
        else if (text[i] == '%' && i + 2 < text.size()) {
            out += (char)stoi(text.substr(i + 1, 2), nullptr, 16);
            i += 2;
        }
        else out += text[i];
    }
    return out;
}

string getParam(string querry, string name) {
    string key = name + "=";
    size_t start = 0;
    while (start < querry.size()) {
        size_t end = querry.find('&', start);
        if (end == string::npos) end = querry.size();
        string part = querry.substr(start, end - start);
        if (part.rfind(key, 0) == 0) return urlDecode(part.substr(key.size()));
        start = end + 1;
    }
    return "";
}

bool readFile(string path, string &content) {
    ifstream file(path, ios::binary);
    if (!file) return false;
    stringstream buffer;
    buffer << file.rdbuf();
    content = buffer.str();
    return true;
}

void fill(string &page, string name, string value) {
    string tag = "{{" + name + "}}";
    size_t pos;
    while ((pos = page.find(tag)) != string::npos) page.replace(pos, tag.size(), value);
}

void sendReply(SOCKET client, string status, string type, string body) {
    string reply = "HTTP/1.1 " + status + "\r\n"
                   "Content-Type: " + type + "\r\n"
                   "Content-Length: " + to_string(body.size()) + "\r\n"
                   "Connection: close\r\n\r\n" + body;
    send(client, reply.c_str(), (int)reply.size(), 0);               
}

void handleRequest(SOCKET client, string request) {
    stringstream firstLine(request);
    string method, url;
    firstLine >> method >> url;

    string path = url, query = "";
    size_t q = url.find('?');
    if (q != string::npos) {
        path = url.substr(0, q);
        query = url.substr(q + 1);
    }

    cout << method << " " << url << endl;

    if (path == "/" || path == "/index.html") {
        string page;
        if (!readFile("index.html", page)) {
            sendReply(client, "404 Not Found", "text/plain", "index.html not found");
            return;
        }

        Calculator c;
        if (query != "") {
            c.current = getParam(query, "cur");
            c.previous = getParam(query, "prev");
            c.op = getParam(query, "op");
            c.justCalculated = (getParam(query, "just") == "1");
            if (c.current == "") c.current = "0";
        }
  
        pressKey(c, getParam(query, "key"));

        if (c.history == "" && c.previous != "" && c.op != "")
            c.history = c.previous + " " + symbol(c.op);

        fill(page, "HISTORY", c.history);
        fill(page, "CURRENT", c.current);
        fill(page, "PREV", c.previous);
        fill(page, "OP", c.op);
        fill(page, "JUST", c.justCalculated ? "1" : "0");
        sendReply(client, "200 OK", "text/html; charset=utf-8", page);
    }
    else if (path == "/style.css") {
        string css;
        if (readFile("style.css", css)) sendReply(client, "200 OK", "text/css", css);
        else sendReply(client, "404 Not Found", "text/plain", "style.css not found");
    }
    else {
        sendReply(client, "404 Not Found", "text/plain", "style.css not found");
    }
}

int main() {
     WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Error: could not start networking" << endl;
        return 1;
    }

    // Make a socket and connect it to port 8080 on this computer only
    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // 127.0.0.1
    address.sin_port = htons(PORT);

    if (bind(server, (sockaddr*)&address, sizeof(address)) == SOCKET_ERROR) {
        cout << "Error: port " << PORT << " is busy. Close the other server first." << endl;
        return 1;
    }
    listen(server, 10);

    cout << "=== CU Calculator server ===" << endl;
    cout << "Open http://localhost:" << PORT << " in your browser" << endl;
    cout << "Press Ctrl+C to stop" << endl << endl;

    while (true) {
        SOCKET client = accept(server, NULL, NULL);
        if (client == INVALID_SOCKET) continue;

        char buffer[4096];
        int size = recv(client, buffer, sizeof(buffer) - 1, 0);
        if (size > 0) {
            buffer[size] = '\0';
            handleRequest(client, buffer);
        }
        closesocket(client);
    }

    closesocket(server);
    WSACleanup();
    return 0;
}

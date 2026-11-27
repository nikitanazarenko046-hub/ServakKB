#include<string>

int openDB();
int createTable();
int checkAuth(std::string& username,std::string& password,std::string& response);
std::string hashPassword(const std::string& password);

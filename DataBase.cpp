#include "DbS.h"
#include<sqlite3.h>
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

sqlite3* db;

// Хэширование пароля алгоритмом SHA-256 (встроенная в Windows библиотека bcrypt).
// Из пароля получается строка из 64 символов, по ней нельзя вернуть исходный пароль.
std::string hashPassword(const std::string& password) {
	BCRYPT_ALG_HANDLE alg = nullptr;
	BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);

	unsigned char hash[32]; // SHA-256 всегда даёт 32 байта
	BCryptHash(alg, nullptr, 0, (PUCHAR)password.c_str(), (ULONG)password.size(), hash, sizeof(hash));
	BCryptCloseAlgorithmProvider(alg, 0);

	// переводим 32 байта в читаемую строку из шестнадцатеричных символов
	const char* digits = "0123456789abcdef";
	std::string result;
	for (int i = 0; i < 32; i++) {
		result += digits[hash[i] >> 4];
		result += digits[hash[i] & 15];
	}
	return result;
}

int openDB(){
	int result = sqlite3_open("dataBase", &db);
	return result;
}
int createTable(){
	std::string sql = "CREATE TABLE IF NOT EXISTS USERS("
		"ID INTEGER PRIMARY KEY AUTOINCREMENT,"
		"LOGIN TEXT NOT NULL,"
		"PASSWORD TEXT NOT NULL);";

	int result = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr);
	return result;
}
int checkAuth(std::string& username, std::string& password, std::string& response){
	std::string sql = "SELECT PASSWORD FROM USERS WHERE LOGIN =?;";
	std::string hash = hashPassword(password); // дальше работаем только с хэшем, а не с самим паролем

	sqlite3_stmt* stmt;
	int result= sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr);
	if (result != SQLITE_OK)
	{
		response = "INVALID RESPONSE";
			return result;
	}
	result = sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
	if (result != SQLITE_OK)
	{
		response = "INVALID BIND";
		return result;
	}
	result = sqlite3_step(stmt);
	if (result==SQLITE_ROW)
	{
		const unsigned char*storyPassword= sqlite3_column_text(stmt, 0);
		std::string dbpassword = reinterpret_cast<const char*>(storyPassword);
		if (dbpassword == hash)
		{
			response = "Vossol ";
		}
		else {
			response = "введен неверный пароль";
			sqlite3_finalize(stmt);
			return -1; // -1 значит "неверный пароль", сервер попросит ввести его заново
		}
		sqlite3_finalize(stmt);
	}

	else {
		sqlite3_finalize(stmt);
		std::string sql1 = "INSERT INTO USERS(LOGIN, PASSWORD) VALUES(?,?);";
		sqlite3_stmt* stmt1;
		int result = sqlite3_prepare_v2(db, sql1.c_str(), -1, &stmt1, nullptr);
		sqlite3_bind_text(stmt1, 1, username.c_str(), -1, SQLITE_TRANSIENT);
		sqlite3_bind_text(stmt1, 2, hash.c_str(), -1, SQLITE_TRANSIENT); // в базу кладём хэш
		 sqlite3_step(stmt1);
		response = "xorosh";
		sqlite3_finalize(stmt1);
	}
	return 0;
}

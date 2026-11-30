#include "DataBase.h"
#include <Windows.h>
#include <wincrypt.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <sqlite3.h>

#pragma comment(lib, "advapi32.lib")

sqlite3* db;

std::string toHex(const BYTE* data, DWORD len) {
	std::ostringstream oss;
	for (DWORD i = 0; i < len; i++) {
		oss << std::hex << std::setw(2) << std::setfill('0') << (int)data[i];
	}
	return oss.str();
}

std::string makeSalt() {
	BYTE buf[8];
	HCRYPTPROV prov;
	CryptAcquireContext(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT);
	CryptGenRandom(prov, sizeof(buf), buf);
	std::string salt = toHex(buf, sizeof(buf));
	CryptReleaseContext(prov, 0);
	return salt;
}

std::string hashPassword(const std::string& password, const std::string& salt) {
	std::string data = password + salt;
	HCRYPTPROV prov;
	HCRYPTHASH hash;
	BYTE hashBuf[32];
	DWORD hashLen = sizeof(hashBuf);

	CryptAcquireContext(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT);
	CryptCreateHash(prov, CALG_SHA_256, 0, 0, &hash);
	CryptHashData(hash, (BYTE*)data.c_str(), (DWORD)data.size(), 0);
	CryptGetHashParam(hash, HP_HASHVAL, hashBuf, &hashLen, 0);
	CryptDestroyHash(hash);
	CryptReleaseContext(prov, 0);
	return toHex(hashBuf, hashLen);
}

int openDB() {
	return sqlite3_open("db", &db);
}

int createTable() {
	const char* sql =
		"CREATE TABLE IF NOT EXISTS USERS("
		"ID INTEGER PRIMARY KEY AUTOINCREMENT, "
		"LOGIN TEXT NOT NULL UNIQUE, "
		"SALT TEXT NOT NULL, "
		"HASH TEXT NOT NULL);";

	return sqlite3_exec(db, sql, nullptr, nullptr, nullptr);
}

int checkAuth(const std::string& username, const std::string& password, std::string& response) {
	const char* findSql = "SELECT SALT, HASH FROM USERS WHERE LOGIN = ?";
	sqlite3_stmt* stmt = nullptr;

	int result = sqlite3_prepare_v2(db, findSql, -1, &stmt, nullptr);
	if (result != SQLITE_OK) {
		response = "Database error";
		return result;
	}

	sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
	result = sqlite3_step(stmt);

	if (result == SQLITE_ROW) {
		const char* saltPtr = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
		const char* hashPtr = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
		std::string salt = saltPtr ? saltPtr : "";
		std::string storedHash = hashPtr ? hashPtr : "";
		sqlite3_finalize(stmt);

		if (hashPassword(password, salt) == storedHash) {
			response = "Login successful.";
			return 0;
		}

		response = "Invalid password.";
		return 1;
	}

	sqlite3_finalize(stmt);

	std::string salt = makeSalt();
	std::string hash = hashPassword(password, salt);

	const char* insertSql = "INSERT INTO USERS(LOGIN, SALT, HASH) VALUES (?, ?, ?)";
	sqlite3_stmt* insertStmt = nullptr;
	result = sqlite3_prepare_v2(db, insertSql, -1, &insertStmt, nullptr);
	if (result != SQLITE_OK) {
		response = "Database error";
		return result;
	}

	sqlite3_bind_text(insertStmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(insertStmt, 2, salt.c_str(), -1, SQLITE_TRANSIENT);
	sqlite3_bind_text(insertStmt, 3, hash.c_str(), -1, SQLITE_TRANSIENT);

	result = sqlite3_step(insertStmt);
	sqlite3_finalize(insertStmt);

	if (result != SQLITE_DONE) {
		response = "Registration failed.";
		return result;
	}

	response = "Registered successfully.";
	return 0;
}

#include "game/LocalDB.h"
#include "game/ActiveQuestions.h"
#include <sqlite3.h>
#include <stdexcept>

namespace game {
    namespace {
        void check(sqlite3* db, int rc) {
            if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW)
                throw std::runtime_error(sqlite3_errmsg(db));
        }
        void exec(sqlite3* db, const char* sql) {
            check(db, sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
        }
        struct Statement {
            sqlite3* db;
            sqlite3_stmt* stmt = nullptr;
            Statement(sqlite3* d, const char* sql) : db(d) {
                check(db, sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr));
            }
            ~Statement() { sqlite3_finalize(stmt); }
            void integer(int i, std::int64_t n) { check(db, sqlite3_bind_int64(stmt, i, n)); }
            void text(int i, const std::string& s) {
                check(db, sqlite3_bind_text(stmt, i, s.c_str(), -1, SQLITE_TRANSIENT));
            }
            void run() {
                check(db, sqlite3_step(stmt));
                check(db, sqlite3_reset(stmt));
                check(db, sqlite3_clear_bindings(stmt));
            }
        };
        struct Transaction {
            sqlite3* db;
            bool done = false;
            explicit Transaction(sqlite3* d) : db(d) { exec(db, "BEGIN"); }
            void commit() {
                exec(db, "COMMIT");
                done = true;
            }
            ~Transaction() {
                if (!done)
                    sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
            }
        };
    } // namespace
    LocalDB::LocalDB(const std::filesystem::path& path) {
        int rc = sqlite3_open(path.u8string().c_str(), &db_);
        if (rc != SQLITE_OK) {
            std::string e = sqlite3_errmsg(db_);
            sqlite3_close(db_);
            db_ = nullptr;
            throw std::runtime_error(e);
        }
        try {
            setupDB();
        } catch (...) {
            sqlite3_close(db_);
            db_ = nullptr;
            throw;
        }
    }
    LocalDB::~LocalDB() { sqlite3_close(db_); }
    void LocalDB::setupDB() {
        exec(db_,
             "CREATE TABLE IF NOT EXISTS Questions(QuestionID INT PRIMARY KEY NOT NULL "
             "UNIQUE,Question CHAR(255),ExpiryDate DATETIME,Category INT,Type INT);"
             "CREATE TABLE IF NOT EXISTS Answers(QuestionID INT NOT NULL,AnswerID INT NOT "
             "NULL,Answer TEXT(255),Weight REAL,PRIMARY KEY(QuestionID,AnswerID));"
             "CREATE TABLE IF NOT EXISTS AnswerKey(QuestionID INTEGER PRIMARY KEY,AnswerID "
             "INTEGER,ActivationDate DATETIME,Source CHAR(255));"
             "CREATE TABLE IF NOT EXISTS Predictions(QuestionID INT,Survey INT DEFAULT(0),AnswerID "
             "INT,DateAnswered DATETIME,Wager INTEGER DEFAULT(0),PRIMARY KEY(QuestionID,Survey));");
    }
    void LocalDB::insertQuestions(const std::vector<Question>& questions, std::int64_t now,
                                  ActiveQuestionList& active) {
        Transaction tx(db_);
        Statement q(db_, "INSERT OR IGNORE INTO Questions VALUES(?,?,?,?,?)");
        Statement a(db_, "INSERT OR IGNORE INTO Answers(QuestionID,AnswerID,Answer) VALUES(?,?,?)");
        std::vector<std::pair<int, float>> pending;
        for (const auto& item : questions) {
            q.integer(1, item.id);
            q.text(2, item.text);
            q.integer(3, item.expires);
            q.integer(4, item.category);
            q.integer(5, item.type);
            q.run();
            if (sqlite3_changes(db_))
                pending.emplace_back(item.id, float(double(item.expires) - double(now)));
            for (const auto& answer : item.answers) {
                a.integer(1, item.id);
                a.integer(2, answer.id);
                a.text(3, answer.text);
                a.run();
            }
        }
        tx.commit();
        for (auto p : pending)
            active.pushNewQuestion(p.first, p.second);
    }
    void LocalDB::insertAnswers(const std::vector<AnswerKey>& answers) {
        Transaction tx(db_);
        Statement a(db_, "INSERT OR IGNORE INTO AnswerKey VALUES(?,?,?,?)");
        for (const auto& x : answers) {
            a.integer(1, x.questionId);
            a.integer(2, x.answerId);
            a.integer(3, x.activationDate);
            a.text(4, x.source);
            a.run();
        }
        tx.commit();
    }
    std::vector<int> LocalDB::unansweredQuestions() {
        Statement q(db_, "SELECT QuestionID FROM Predictions WHERE NOT EXISTS (SELECT * FROM "
                         "AnswerKey WHERE AnswerKey.QuestionID=Predictions.QuestionID)");
        std::vector<int> ids;
        int rc;
        while ((rc = sqlite3_step(q.stmt)) == SQLITE_ROW)
            ids.push_back(sqlite3_column_int(q.stmt, 0));
        check(db_, rc);
        return ids;
    }
    void LocalDB::setActiveQuestion(int question) { activeQuestion_ = question; }
    int LocalDB::activeQuestionID() const { return activeQuestion_; }
    int LocalDB::questionWager(int question) {
        Statement q(db_, "SELECT Wager FROM Predictions WHERE QuestionID=? LIMIT 1");
        q.integer(1, question);
        int rc = sqlite3_step(q.stmt);
        check(db_, rc);
        return rc == SQLITE_ROW ? sqlite3_column_int(q.stmt, 0) : 0;
    }
    void LocalDB::setWager(int wager) {
        if (wager < 1 || wager > 5 || activeQuestion_ < 0)
            throw std::invalid_argument("Invalid follower wager");
        Statement q(db_, "UPDATE Predictions SET Wager=? WHERE QuestionID=?");
        q.integer(1, wager);
        q.integer(2, activeQuestion_);
        q.run();
    }
    bool LocalDB::questionHasAnswer(int question) {
        Statement q(db_, "SELECT 1 FROM AnswerKey WHERE QuestionID=?");
        q.integer(1, question);
        int rc = sqlite3_step(q.stmt);
        check(db_, rc);
        return rc == SQLITE_ROW;
    }
    bool LocalDB::haveCorrectPrediction(int question) {
        Statement q(db_,
                    "SELECT 1 FROM Predictions P JOIN AnswerKey K ON P.QuestionID=K.QuestionID AND "
                    "P.AnswerID=K.AnswerID WHERE P.Survey=0 AND P.QuestionID=?");
        q.integer(1, question);
        int rc = sqlite3_step(q.stmt);
        check(db_, rc);
        return rc == SQLITE_ROW;
    }
    int LocalDB::playerPrediction(int question) {
        Statement q(db_, "SELECT AnswerID FROM Predictions WHERE Survey=0 AND QuestionID=?");
        q.integer(1, question);
        int rc = sqlite3_step(q.stmt);
        check(db_, rc);
        return rc == SQLITE_ROW ? sqlite3_column_int(q.stmt, 0) : -1;
    }
    int LocalDB::correctAnswer(int question) {
        Statement q(db_, "SELECT AnswerID FROM AnswerKey WHERE QuestionID=?");
        q.integer(1, question);
        int rc = sqlite3_step(q.stmt);
        check(db_, rc);
        return rc == SQLITE_ROW ? sqlite3_column_int(q.stmt, 0) : -1;
    }
    void LocalDB::postPrediction(int question, int answer, int survey, std::int64_t time) {
        if (survey != 0 && survey != 1)
            throw std::invalid_argument("Invalid survey flag");
        Statement q(db_,
                    "INSERT OR IGNORE INTO "
                    "Predictions(QuestionID,Survey,AnswerID,DateAnswered,Wager) VALUES(?,?,?,?,0)");
        q.integer(1, question);
        q.integer(2, survey);
        q.integer(3, answer);
        q.integer(4, time);
        q.run();
    }
} // namespace game

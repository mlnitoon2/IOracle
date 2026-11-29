#include "game/XMLToSQL.h"
#include "game/PersistentData.h"
#include "game/ServerData.h"
#include <set>
#include "sys/res/Resources.h"
#include <stdexcept>

namespace game {
    namespace {
        using sys::res::XmlNode;
        std::int64_t number(const std::string& s) {
            size_t end = 0;
            auto n = std::stoll(s, &end);
            if (end != s.size())
                throw std::runtime_error("Invalid integer in server XML");
            return n;
        }
        int intAttr(const XmlNode& n, const char* k) {
            auto x = number(n.attr(k, "0"));
            if (x < INT32_MIN || x > INT32_MAX)
                throw std::runtime_error("Out-of-range XML integer");
            return static_cast<int>(x);
        }
    } // namespace
    LoginReply parseLogin(const std::string& xml) {
        auto root = sys::res::parseXML(xml);
        if (root.name != "login")
            throw std::runtime_error("Expected login XML");
        LoginReply r;
        for (const auto& n : root.children) {
            if (n.name == "time")
                r.serverTime = number(n.text);
            if (n.name == "version")
                r.version = n.text;
        }
        r.accepted = r.version == "1.0";
        return r;
    }
    std::vector<Question> XMLToSQL::insertNewQuestions(const std::string& xml) {
        auto root = sys::res::parseXML(xml);
        if (root.name != "qs")
            throw std::runtime_error("Expected qs XML");
        std::vector<Question> result;
        for (const auto& n : root.children)
            if (n.name == "q") {
                Question q{intAttr(n, "i"),          intAttr(n, "c"), intAttr(n, "t"),
                           number(n.attr("e", "0")), n.attr("q"),     {}};
                for (const auto& a : n.children)
                    if (a.name == "a")
                        q.answers.push_back({intAttr(a, "i"), a.attr("a")});
                result.push_back(std::move(q));
            }
        return result;
    }
    std::vector<AnswerKey> XMLToSQL::insertNewAnswers(const std::string& xml) {
        auto root = sys::res::parseXML(xml);
        if (root.name != "answers")
            throw std::runtime_error("Expected answers XML");
        std::vector<AnswerKey> result;
        for (const auto& n : root.children)
            if (n.name == "answer")
                result.push_back({intAttr(n, "questionID"), intAttr(n, "answerID"),
                                  number(n.attr("activationDate", "0")), n.attr("source")});
        return result;
    }
    void XMLToSQL::adjustPlantInfo(const std::string& xml, PersistentData& data) {
        std::vector<PersistentData::PlantStoreInfo> next;
        std::set<int> ids;
        for (const auto& p : parsePlantInfo(xml)) {
            if (p.i < 0 || p.i > 11 || !ids.insert(p.i).second || p.pop < 0 || p.rr < 0 || p.rt < 0)
                throw std::runtime_error("Invalid plant catalog");
            next.push_back({p.i, 0, p.pop, p.rr, p.rt, p.l, p.d});
        }
        data.replacePlantStoreInfo(std::move(next));
    }
    void XMLToSQL::adjustSettings(const std::string& xml, PersistentData& data) {
        auto settings = parseSettings(xml);
        if (auto it = settings.find("ShowAds"); it != settings.end()) {
            if (it->second != 0 && it->second != 1)
                throw std::runtime_error("Invalid ShowAds");
            data.setShowAds(static_cast<int>(it->second));
        }
    }
} // namespace game

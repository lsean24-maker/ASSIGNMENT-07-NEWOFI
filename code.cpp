#include "code.h"
#include <iostream>
#include <random>
#include <chrono>
using namespace std;

bool observeBernoulli(double p, int seed) {
    if (p < 0.0 || p > 1.0)
        throw runtime_error("Bernoulli parameter out of range");
    mt19937 rng(seed);
    bernoulli_distribution dist(p);
    return dist(rng);
}

int observeUniformInt(int minInclusive, int maxInclusive, int seed) {
    if (minInclusive > maxInclusive)
        throw runtime_error("Negative value not allowed");
    mt19937 rng(seed);
    uniform_int_distribution<int> dist(minInclusive, maxInclusive);
    return dist(rng);
}

double calcPlayProb(Team& team, Play play) {
    double passSum = 0.0, rushSum = 0.0;
    int passCount = 0, rushCount = 0;

    for (auto& p : team.roster) {
        if (p.position == PlayerPosition::QB || p.position == PlayerPosition::WR ||
            p.position == PlayerPosition::TE) {
            passSum += p.rating;
            passCount++;
        }
        if (p.position == PlayerPosition::QB || p.position == PlayerPosition::RB) {
            rushSum += p.rating;
            rushCount++;
        }
    }
    double r_pass = (passCount > 0) ? passSum / passCount : 0.0;
    double r_rush = (rushCount > 0) ? rushSum / rushCount : 0.0;
    double total = r_pass + r_rush;
    if (total == 0) return 0.5;
    return (play == Play::PASSING) ? r_pass / total : r_rush / total;
}

Player& getQB(Team& team) {
    for (auto& p : team.roster)
        if (p.position == PlayerPosition::QB)
            return p;
    throw runtime_error("No QB found");
}

Player& getPlayer(Team& team, Play play, int seed) {
    vector<int> eligible;
    for (int i = 0; i < (int)team.roster.size(); ++i) {
        PlayerPosition pos = team.roster[i].position;
        if (play == Play::PASSING && (pos == PlayerPosition::WR || pos == PlayerPosition::TE))
            eligible.push_back(i);
        if (play == Play::RUSHING && (pos == PlayerPosition::RB || pos == PlayerPosition::QB))
            eligible.push_back(i);
    }
    if (eligible.empty())
        throw runtime_error("No eligible player found");
    int idx = observeUniformInt(0, (int)eligible.size() - 1, seed);
    return team.roster[eligible[idx]];
}

bool execPassingPlay(Team& team, Player& qb, Player& receiverOrTE,
                     Scoreboard& sb, int seed) {
    (void)team;
    double p_pass = (qb.rating + receiverOrTE.rating) / 300.0;
    bool success = observeBernoulli(p_pass, seed);

    qb.game_stats.num_pass_attempts++;
    receiverOrTE.game_stats.num_pass_attempts++;

    if (success) {
        qb.game_stats.num_pass_completions++;
        receiverOrTE.game_stats.num_pass_completions++;
        int yards = observeUniformInt(5, 30, seed);
        qb.game_stats.yards_passing += yards;
        receiverOrTE.game_stats.yards_passing += yards;
        sb.yards_to_go -= yards;
        if (sb.yards_to_go <= 0) {
            qb.game_stats.num_touchdowns++;
            receiverOrTE.game_stats.num_touchdowns++;
            sb.home_score += 6;
        }
        return true;
    }
    return false;
}

bool execRushingPlay(Team& team, Player& qb, Player& rusher,
                     Scoreboard& sb, int seed) {
    (void)team;
    double p_run = (qb.rating + rusher.rating) / 300.0;
    bool success = observeBernoulli(p_run, seed);

    rusher.game_stats.num_rush_attempts++;

    if (success) {
        int yards = observeUniformInt(1, 5, seed);
        rusher.game_stats.yards_rushing += yards;
        sb.yards_to_go -= yards;
        if (sb.yards_to_go <= 0) {
            rusher.game_stats.num_touchdowns++;
            sb.home_score += 6;
        }
        return true;
    }
    return false;
}

void displayScoreboard(const string& home, const string& away,
                       const Scoreboard& sb) {
    cout << home << ": " << sb.home_score << " - "
         << away << ": " << sb.away_score << endl;
}

void displayTeamStats(const Team& team, const string& home,
                      const string& away, const Scoreboard& sb) {
    cout << "\nFinal score:\n";
    cout << home << ": " << sb.home_score << " - "
         << away << ": " << sb.away_score << endl;
    cout << "\nGame statistics of " << home << " players:\n";
    for (const auto& p : team.roster) {
        cout << p.name << " — "
             << "Pass Att: " << p.game_stats.num_pass_attempts
             << ", Comp: " << p.game_stats.num_pass_completions
             << ", Rush Att: " << p.game_stats.num_rush_attempts
             << ", TD: " << p.game_stats.num_touchdowns
             << ", Yds Pass: " << p.game_stats.yards_passing
             << ", Yds Rush: " << p.game_stats.yards_rushing << endl;
    }
}

void simulatePossession(Team& team, Scoreboard& sb) {
    int seed = static_cast<int>(
        chrono::steady_clock::now().time_since_epoch().count());
    sb.current_down = 1;
    sb.yards_to_go = 10;
    Player& qb = getQB(team);

    while (sb.current_down <= 4 && sb.yards_to_go > 0) {
        double probPass = calcPlayProb(team, Play::PASSING);
        bool isPass = observeBernoulli(probPass, seed + sb.current_down);
        bool success = false;
        if (isPass) {
            Player& rec = getPlayer(team, Play::PASSING, seed + 10);
            success = execPassingPlay(team, qb, rec, sb, seed + 20);
        } else {
            Player& run = getPlayer(team, Play::RUSHING, seed + 30);
            success = execRushingPlay(team, qb, run, sb, seed + 40);
        }
        if (!success)
            sb.current_down++;
        if (sb.yards_to_go <= 0)
            break;
    }
}

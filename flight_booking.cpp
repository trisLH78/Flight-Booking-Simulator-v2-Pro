// Flight Booking & Route Optimizer — CLI v1.2 (C++20)
// ---------------------------------------------------
// Build (Windows/MinGW):
//   g++ -std=c++20 -Wall -Wextra -O2 flight_booking.cpp -o flight_booking.exe
// Run:
//   .\flight_booking.exe
//
// Files expected in working directory (create if missing):
//   cities.csv   : id,name
//   flights.csv  : id,from,to,price,seats_total,seats_available,depart_time
//   bookings.csv : booking_id,passenger,flight_id
//
// Example (no headers):
//   cities.csv:
//     1,Cape Town
//     2,Johannesburg
//     3,Durban
//   flights.csv:
//     100,1,2,1800.5,150,150,2025-08-20T08:00
//     101,2,3,1200.0,100,100,2025-08-20T14:00
//     102,1,3,2100.0,120,120,2025-08-21T09:30
//   bookings.csv (optional): leave empty or omit

#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <limits>
#include <queue>
#include <functional>
#include <algorithm>

using CityID   = int;
using FlightID = int;
using Cost     = double;

constexpr Cost INF_COST = std::numeric_limits<Cost>::infinity();

static std::string trim(std::string s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

struct City {
    CityID id{};
    std::string name;
};

struct Flight {
    FlightID id{};
    CityID from{};
    CityID to{};
    Cost price{};
    int seats_total{};
    int seats_available{};
    std::string depart_time; // ISO‑8601-ish string
};

struct Booking {
    int booking_id{};
    std::string passenger;
    FlightID flight_id{};
};

class CityRepo {
    std::unordered_map<CityID, City> cities_;
public:
    bool load(const std::string& file) {
        std::ifstream in(file);
        if (!in) return false;
        std::string line;
        while (std::getline(in, line)) {
            if (trim(line).empty()) continue;
            std::stringstream ss(line);
            City c; char comma;
            if (!(ss >> c.id)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            std::getline(ss, c.name);
            c.name = trim(c.name);
            cities_[c.id] = std::move(c);
        }
        return true;
    }
    const City* get(CityID id) const {
        auto it = cities_.find(id);
        return it == cities_.end() ? nullptr : &it->second;
    }
    const auto& all() const { return cities_; }
};

class FlightRepo {
    std::unordered_map<FlightID, Flight> flights_;
    std::unordered_map<CityID, std::vector<FlightID>> adj_; // from city -> flight IDs
public:
    bool load(const std::string& file) {
        std::ifstream in(file);
        if (!in) return false;
        std::string line;
        while (std::getline(in, line)) {
            if (trim(line).empty()) continue;
            std::stringstream ss(line);
            Flight f; char comma;
            if (!(ss >> f.id)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            if (!(ss >> f.from)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            if (!(ss >> f.to)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            if (!(ss >> f.price)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            if (!(ss >> f.seats_total)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            if (!(ss >> f.seats_available)) continue;
            if (!(ss >> comma) || comma != ',') {
                // no depart time -> allow empty
                f.depart_time.clear();
            } else {
                std::getline(ss, f.depart_time);
                f.depart_time = trim(f.depart_time);
            }
            flights_[f.id] = f;
            adj_[f.from].push_back(f.id);
        }
        return true;
    }

    bool save(const std::string& file) const {
        std::ofstream out(file, std::ios::trunc);
        if (!out) return false;
        for (const auto& [id, f] : flights_) {
            out << f.id << ',' << f.from << ',' << f.to << ','
                << std::fixed << std::setprecision(2) << f.price << ','
                << f.seats_total << ','
                << f.seats_available << ','
                << f.depart_time << '\n';
        }
        return true;
    }

    const Flight* get(FlightID id) const {
        auto it = flights_.find(id);
        return it == flights_.end() ? nullptr : &it->second;
    }
    Flight* get_mut(FlightID id) {
        auto it = flights_.find(id);
        return it == flights_.end() ? nullptr : &it->second;
    }

    std::vector<FlightID> from(CityID id) const {
        auto it = adj_.find(id);
        return it == adj_.end() ? std::vector<FlightID>{} : it->second;
    }

    bool reserve_seat(FlightID id) {
        auto* f = get_mut(id);
        if (!f || f->seats_available <= 0) return false;
        --f->seats_available;
        return true;
    }

    const auto& all() const { return flights_; }
};

class BookingRepo {
    std::vector<Booking> bookings_;
    int next_id_ = 1;
public:
    bool load(const std::string& file) {
        std::ifstream in(file);
        if (!in) return false;
        std::string line;
        while (std::getline(in, line)) {
            if (trim(line).empty()) continue;
            std::stringstream ss(line);
            Booking b; char comma;
            if (!(ss >> b.booking_id)) continue;
            if (!(ss >> comma) || comma != ',') continue;
            std::getline(ss, b.passenger, ',');
            if (!(ss >> b.flight_id)) continue;
            bookings_.push_back(b);
            next_id_ = std::max(next_id_, b.booking_id + 1);
        }
        return true;
    }
    bool save(const std::string& file) const {
        std::ofstream out(file, std::ios::trunc);
        if (!out) return false;
        for (const auto& b : bookings_) {
            out << b.booking_id << ',' << b.passenger << ',' << b.flight_id << '\n';
        }
        return true;
    }
    int add(std::string passenger, FlightID flightId) {
        bookings_.push_back({next_id_++, std::move(passenger), flightId});
        return bookings_.back().booking_id;
    }
    const auto& all() const { return bookings_; }
};

// ---------- Dijkstra ----------
struct PathNode {
    CityID city{};
    Cost cost{};
    bool operator>(const PathNode& other) const { return cost > other.cost; }
};

struct RouteResult {
    std::vector<CityID> cities;
    Cost total_cost = INF_COST;
};

RouteResult cheapest_route(const CityRepo& cities, const FlightRepo& flights, CityID src, CityID dst) {
    std::unordered_map<CityID, Cost> dist;
    std::unordered_map<CityID, CityID> prev;

    for (const auto& [id, _] : cities.all()) dist[id] = INF_COST;
    if (!cities.get(src) || !cities.get(dst)) return {}; // invalid ids

    dist[src] = 0;
    std::priority_queue<PathNode, std::vector<PathNode>, std::greater<PathNode>> pq;
    pq.push({src, 0});

    while (!pq.empty()) {
        auto [u, d] = pq.top(); pq.pop();
        if (u == dst) break;
        if (d != dist[u]) continue;

        for (FlightID fid : flights.from(u)) {
            const Flight* f = flights.get(fid);
            if (!f || f->seats_available <= 0) continue; // skip sold-out links
            Cost nd = d + f->price;
            if (nd < dist[f->to]) {
                dist[f->to] = nd;
                prev[f->to] = u;
                pq.push({f->to, nd});
            }
        }
    }

    RouteResult res;
    res.total_cost = dist[dst];
    if (res.total_cost == INF_COST) return res;

    // Reconstruct path
    std::vector<CityID> path;
    for (CityID at = dst; at != src; at = prev[at]) path.push_back(at);
    path.push_back(src);
    std::reverse(path.begin(), path.end());
    res.cities = std::move(path);
    return res;
}

// ---------- CLI helpers ----------
static void list_cities(const CityRepo& cr) {
    std::cout << "\nCities:\n";
    for (const auto& [id, c] : cr.all()) {
        std::cout << "  " << id << " : " << c.name << '\n';
    }
}

static void list_flights(const CityRepo& cr, const FlightRepo& fr) {
    std::cout << "\nFlights:\n";
    std::cout << std::left << std::setw(6) << "ID"
              << std::setw(14) << "FROM"
              << std::setw(14) << "TO"
              << std::right << std::setw(10) << "PRICE"
              << std::setw(10) << "SEATS"
              << std::setw(22) << "DEPART\n";
    for (const auto& [id, f] : fr.all()) {
        const auto* cfrom = cr.get(f.from);
        const auto* cto   = cr.get(f.to);
        std::cout << std::left << std::setw(6) << f.id
                  << std::setw(14) << (cfrom ? cfrom->name : ("#" + std::to_string(f.from)))
                  << std::setw(14) << (cto   ? cto->name   : ("#" + std::to_string(f.to)))
                  << std::right << std::setw(10) << std::fixed << std::setprecision(2) << f.price
                  << std::setw(5) << ' ' << std::setw(4) << f.seats_available << '/' << std::setw(4) << f.seats_total
                  << std::setw(10) << ' ' << f.depart_time << '\n';
    }
}

static void do_route_search(const CityRepo& cr, const FlightRepo& fr) {
    CityID src{}, dst{};
    std::cout << "\nEnter source city ID: ";
    std::cin >> src;
    std::cout << "Enter destination city ID: ";
    std::cin >> dst;

    auto res = cheapest_route(cr, fr, src, dst);
    if (res.total_cost == INF_COST) {
        std::cout << "No available route (check city IDs or seat availability).\n";
        return;
    }
    std::cout << "Cheapest route (cost " << std::fixed << std::setprecision(2) << res.total_cost << "):\n  ";
    for (size_t i = 0; i < res.cities.size(); ++i) {
        const auto* c = cr.get(res.cities[i]);
        std::cout << (c ? c->name : ("#" + std::to_string(res.cities[i])));
        if (i + 1 < res.cities.size()) std::cout << " -> ";
    }
    std::cout << "\n";
}

static void do_booking(const CityRepo& cr, FlightRepo& fr, BookingRepo& br,
                       const std::string& flights_csv, const std::string& bookings_csv) {
    FlightID fid{};
    std::string name;
    std::cout << "\nEnter Flight ID to book: ";
    std::cin >> fid;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::cout << "Passenger name: ";
    std::getline(std::cin, name);
    name = trim(name);
    if (name.empty()) { std::cout << "Name cannot be empty.\n"; return; }

    const Flight* f = fr.get(fid);
    if (!f) { std::cout << "No such flight.\n"; return; }
    if (f->seats_available <= 0) { std::cout << "Flight is sold out.\n"; return; }

    if (!fr.reserve_seat(fid)) {
        std::cout << "Failed to reserve seat.\n"; return;
    }
    int bid = br.add(name, fid);
    // Persist both immediately
    if (!fr.save(flights_csv))  std::cout << "Warning: failed to save " << flights_csv << "\n";
    if (!br.save(bookings_csv)) std::cout << "Warning: failed to save " << bookings_csv << "\n";

    const auto* cfrom = cr.get(f->from);
    const auto* cto   = cr.get(f->to);
    std::cout << "Booking successful! #" << bid
              << "  " << name << " — "
              << (cfrom ? cfrom->name : ("#" + std::to_string(f->from))) << " -> "
              << (cto   ? cto->name   : ("#" + std::to_string(f->to)))
              << "  (" << fid << ")\n";
}

static void list_bookings(const CityRepo& cr, const FlightRepo& fr, const BookingRepo& br) {
    std::cout << "\nBookings:\n";
    if (br.all().empty()) { std::cout << "  (none)\n"; return; }
    for (const auto& b : br.all()) {
        const Flight* f = fr.get(b.flight_id);
        const auto* cfrom = f ? cr.get(f->from) : nullptr;
        const auto* cto   = f ? cr.get(f->to)   : nullptr;
        std::cout << "  #" << b.booking_id << " " << b.passenger << " — "
                  << (cfrom ? cfrom->name : (f ? ("#" + std::to_string(f->from)) : "?")) << " -> "
                  << (cto   ? cto->name   : (f ? ("#" + std::to_string(f->to))   : "?"))
                  << "  (Flight " << b.flight_id << ")\n";
    }
}

int main() {
    const std::string cities_csv   = "cities.csv";
    const std::string flights_csv  = "flights.csv";
    const std::string bookings_csv = "bookings.csv";

    CityRepo cities;
    FlightRepo flights;
    BookingRepo bookings;

    bool ok = true;
    if (!cities.load(cities_csv))   { std::cout << "Error: failed to load " << cities_csv << "\n"; ok = false; }
    if (!flights.load(flights_csv)) { std::cout << "Error: failed to load " << flights_csv << "\n"; ok = false; }
    // bookings optional; will be created if missing
    bookings.load(bookings_csv);

    if (!ok) {
        std::cout << "\nPlace the CSV files next to the executable and try again.\n";
        return 1;
    }

    while (true) {
        std::cout << "\n==== Flight Booking System ====\n"
                  << "1. List cities\n"
                  << "2. List flights\n"
                  << "3. Search cheapest route\n"
                  << "4. Book a seat\n"
                  << "5. View bookings\n"
                  << "0. Exit\n"
                  << "Choice: ";
        int choice{};
        if (!(std::cin >> choice)) break;

        switch (choice) {
            case 1: list_cities(cities); break;
            case 2: list_flights(cities, flights); break;
            case 3: do_route_search(cities, flights); break;
            case 4: do_booking(cities, flights, bookings, flights_csv, bookings_csv); break;
            case 5: list_bookings(cities, flights, bookings); break;
            case 0:
                // final save (bookings already saved on add; flights saved on reserve)
                bookings.save(bookings_csv);
                flights.save(flights_csv);
                std::cout << "Goodbye!\n";
                return 0;
            default:
                std::cout << "Invalid choice.\n";
                break;
        }
    }
    return 0;
}

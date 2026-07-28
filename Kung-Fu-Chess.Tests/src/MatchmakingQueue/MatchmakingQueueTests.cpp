#include "ThirdParty/doctest.h"

#include "lobby/MatchmakingQueue.h"

TEST_SUITE("MatchmakingQueue::enqueue") {

TEST_CASE("a lone enqueue leaves the account waiting, unmatched") {
    MatchmakingQueue queue;

    queue.enqueue(1, 1200);

    CHECK(queue.poll(1) == std::nullopt);
}

TEST_CASE("a second distinct enqueue pairs immediately, earlier arrival white, later arrival black") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    std::optional<int> paired_with = queue.enqueue(2, 1200);

    CHECK(paired_with == 1);

    std::optional<Match> match_1 = queue.poll(1);
    std::optional<Match> match_2 = queue.poll(2);

    REQUIRE(match_1.has_value());
    REQUIRE(match_2.has_value());
    CHECK(match_1->room_code == match_2->room_code);
    CHECK(match_1->color == Color::w);
    CHECK(match_2->color == Color::b);
}

TEST_CASE("a third enqueue after a pair has formed waits alone") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);
    queue.enqueue(3, 1200);

    CHECK(queue.poll(3) == std::nullopt);
}

TEST_CASE("a duplicate enqueue while still waiting does not create a ghost slot") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);

    CHECK(queue.poll(1).has_value());

    queue.enqueue(3, 1200);

    CHECK(queue.poll(3) == std::nullopt);
}

TEST_CASE("a duplicate enqueue while still waiting refreshes its wait-clock instead of preserving the original") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.tick(15000);
    queue.enqueue(1, 1200);
    queue.tick(10000);

    CHECK(queue.waiting_ms(1) == 10000);
}

TEST_CASE("a duplicate enqueue on an unpolled pending match is a silent no-op") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);
    queue.enqueue(1, 1200);

    std::optional<Match> match_1 = queue.poll(1);
    std::optional<Match> match_2 = queue.poll(2);
    REQUIRE(match_1.has_value());
    REQUIRE(match_2.has_value());
}

TEST_CASE("an in-band newcomer pairs immediately with the waiting account") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    std::optional<int> paired_with = queue.enqueue(2, 1250);

    CHECK(paired_with == 1);
}

TEST_CASE("an out-of-band newcomer does not pair, both remain waiting") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    std::optional<int> paired_with = queue.enqueue(2, 1800);

    CHECK(paired_with == std::nullopt);
    CHECK(queue.waiting_ms(1).has_value());
    CHECK(queue.waiting_ms(2).has_value());
}

TEST_CASE("a newcomer pairs with the oldest in-band waiter, leaving out-of-band waiters queued") {
    MatchmakingQueue queue;
    queue.enqueue(1, 2000);
    queue.enqueue(2, 1200);

    std::optional<int> paired_with = queue.enqueue(3, 1210);

    CHECK(paired_with == 2);
    CHECK(queue.waiting_ms(1).has_value());
}

TEST_CASE("a rating difference exactly at the matchmaking band still pairs") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    std::optional<int> paired_with = queue.enqueue(2, 1400);

    CHECK(paired_with == 1);
}

TEST_CASE("a rating difference one point past the matchmaking band does not pair") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    std::optional<int> paired_with = queue.enqueue(2, 1401);

    CHECK(paired_with == std::nullopt);
}

TEST_CASE("two mutually out-of-band waiters are both tracked simultaneously") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.tick(1000);
    queue.enqueue(2, 1800);

    CHECK(queue.waiting_ms(1) == 1000);
    CHECK(queue.waiting_ms(2) == 0);
}

TEST_CASE("a duplicate enqueue refreshes a stale rating so a later arrival can match") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(1, 1900);

    std::optional<int> paired_with = queue.enqueue(2, 2000);

    CHECK(paired_with == 1);
}

}

TEST_SUITE("MatchmakingQueue::poll") {

TEST_CASE("polling an account that was never enqueued returns nullopt") {
    MatchmakingQueue queue;

    CHECK(queue.poll(99) == std::nullopt);
}

TEST_CASE("polling a still-waiting, unpaired account returns nullopt") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    CHECK(queue.poll(1) == std::nullopt);
}

TEST_CASE("polling a paired account a second time returns nullopt, since it was already consumed") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);

    CHECK(queue.poll(1).has_value());
    CHECK(queue.poll(1) == std::nullopt);
}

TEST_CASE("polling one paired account leaves the other's match untouched") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);
    queue.poll(1);

    CHECK(queue.poll(2).has_value());
}

}

TEST_SUITE("MatchmakingQueue::cancel") {

TEST_CASE("canceling a waiting account removes it, leaving the next enqueue to wait alone") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    CHECK(queue.cancel(1) == true);

    queue.enqueue(2, 1200);

    CHECK(queue.poll(2) == std::nullopt);
}

TEST_CASE("canceling an account that was never enqueued returns false") {
    MatchmakingQueue queue;

    CHECK(queue.cancel(42) == false);
}

TEST_CASE("canceling an already-paired-but-unpolled account is a safe no-op") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);

    CHECK(queue.cancel(1) == false);
    CHECK(queue.poll(1).has_value());
}

TEST_CASE("canceling the same account twice returns true then false") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    CHECK(queue.cancel(1) == true);
    CHECK(queue.cancel(1) == false);
}

}

TEST_SUITE("MatchmakingQueue::waiting_ms") {

TEST_CASE("an account that was never enqueued has no waiting time") {
    MatchmakingQueue queue;

    CHECK(queue.waiting_ms(7) == std::nullopt);
}

TEST_CASE("an account enqueued right now has waited zero milliseconds") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);

    CHECK(queue.waiting_ms(1) == 0);
}

TEST_CASE("ticks before enqueue don't count toward the wait time") {
    MatchmakingQueue queue;
    queue.tick(5000);
    queue.enqueue(1, 1200);
    queue.tick(3000);
    queue.tick(4000);

    CHECK(queue.waiting_ms(1) == 7000);
}

TEST_CASE("an account that just got paired is no longer waiting") {
    MatchmakingQueue queue;
    queue.enqueue(1, 1200);
    queue.enqueue(2, 1200);

    CHECK(queue.waiting_ms(1) == std::nullopt);
    CHECK(queue.waiting_ms(2) == std::nullopt);
}

}

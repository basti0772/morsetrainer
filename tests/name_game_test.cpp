#include "../MorseTrainer/NameGame.h"
#include <cassert>
#include <cstring>
#include <initializer_list>

struct Child {
  NameGame game;
  uint32_t now;

  void wait(unsigned ms, bool down = false) {
    while (ms--) game.tick(++now, down);
  }
  void listen() {
    for (unsigned i = 0; i < 9000 && !game.accepting(); ++i) wait(1);
    assert(game.accepting());
    wait(1);  // Release both keys before answering a prompt.
  }
  void send(const char* code, unsigned dot) {
    for (const char* p = code; *p; ++p) {
      wait(dot * (*p == '.' ? 1 : 3), true);
      wait(dot);
    }
    wait(1000);
  }
};

int main() {
  char normalized[25];
  assert(normalizeName("Jörg-Anne", normalized) && !strcmp(normalized,"JOERGANNE"));
  assert(normalizeName("Zoë", normalized) && !strcmp(normalized,"ZOE"));
  assert(!normalizeName("Nur123", normalized) && !normalizeName("", normalized));
  assert(!normalizeName("                         ", normalized));
  assert(!normalizeName("ABCDEFGHIJKLMNOPQRSTUVWXYZ", normalized));

  for (int speed : {5, 12, 40}) {
    Child c{{}, UINT32_MAX - 800};
    auto& g = c.game;
    assert(g.start("Anna",speed,2,c.now));
    assert(!g.start("Eva",speed,1,c.now));
    assert(!strcmp(g.distinct,"AN") && g.total()==12);
    const int dot = 1200/speed;
    // The first example spells A with one dot, a gap and one dash.
    c.wait(1600); c.wait(299); assert(!g.sounding);
    c.wait(1); assert(g.sounding);
    c.wait(dot); assert(!g.sounding);
    c.wait(dot); assert(g.sounding);
    c.wait(3*dot); assert(!g.sounding && g.accepting());
    c.wait(1); c.send("-",dot); assert(g.errors==1 && g.correct==0);
    const char* sequence[] = {".-",".-","-.","-.",".-","-.","-.",".-",".-","-.","-.",".-"};
    for (unsigned i=0; i<12; ++i) {
      assert(g.stage==(i<4?Stage::Learn:i<8?Stage::Practice:Stage::Exam));
      c.listen();
      // Consistently slower than the configured tempo, including a hesitant first dot.
      c.send(sequence[i],dot*13/10);
      assert(g.correct==i+1);
    }
    assert(g.stage==Stage::Saving && !g.accepting());
    g.saved(false,c.now); assert(g.stage==Stage::SaveError);
    g.stage=Stage::Saving; g.saved(true,c.now); c.wait(1); assert(g.sounding);
    c.wait(800); assert(!g.sounding && g.stage==Stage::Success);
    assert(g.start("E",speed,1,c.now));
    c.listen(); c.wait(dot,true); g.reset(); c.wait(2000);
    assert(!g.sounding && g.stage==Stage::Ready && !g.name[0] && !g.correct);
  }
}

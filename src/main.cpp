#include <iostream>
#include <string>

#include "hellha/ui/Ui.hpp"

// hellha               start the app (an empty database is seeded on first start)
// hellha --reset-demo  recreate the database from SeedData, then start (PRD Section 17)
int main(int argc, char** argv) {
  bool resetDemo = false;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--reset-demo") {
      resetDemo = true;
    } else {
      std::cerr << "usage: hellha [--reset-demo]\n";
      return 2;
    }
  }
  return hellha::ui::run(resetDemo);
}

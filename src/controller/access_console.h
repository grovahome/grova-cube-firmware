#pragma once

#ifdef GROVA_PAIRED_ACCESS
#include <sodium/utils.h>
#include "controller/access.h"
#include "controller/app.h"

namespace founderAccess {
// Physical USB only. No account edits during a test or while a release can resume.
template <class Console, class Random>
void manageAccess(const char* args, Console& console, bool radioActive, Random fillRandom) {
  if (!strcmp(args, "pause")) {
    console.println(founderApp::setRest(true) ? "Pause saved" : "Check Pause storage");
    return;
  }
  if (!founderApp::stationChangeAllowed() || founderApp::bootAcceptanceBlocksOperation()) {
    console.println("Pairing requires saved Pause, completed boot and no output test");
    return;
  }
  bool ok = false;
  if (!strcmp(args, "reset CONFIRM")) {
    ok = clearAll();
  } else if (!strncmp(args, "revoke ", 7) && strlen(args) == 8) {
    ok = revoke(args[7] - '0');
  } else if ((!strncmp(args, "pair ", 5) || !strncmp(args, "mqtt ", 5)) &&
             strlen(args) > 7 && args[6] == ' ') {
    const unsigned slot = args[5] - '0';
    const bool web = args[0] == 'p';
    const char* name = args + 7;
    const char* key = strchr(name, ' ');
    const size_t size = key ? size_t(key - name) : strlen(name);
    const auto role = size == 6 && !strncmp(name, "viewer", 6) ? Role::Viewer :
                      size == 8 && !strncmp(name, "operator", 8) ? Role::Operator :
                      size == 5 && !strncmp(name, "admin", 5) ? Role::Administrator : Role::None;
    if (web && !key && radioActive) {
      uint8_t entropy[16] = {};
      char password[PasswordChars + 1];
      fillRandom(entropy, sizeof(entropy));
      ok = pairHttp(slot, role, entropy, password);
      if (ok) console.printf("User grova%u, password %s\n", slot, password);
      sodium_memzero(password, sizeof(password));
      sodium_memzero(entropy, sizeof(entropy));
    } else if (!web && key) {
      ok = pairMqtt(slot, role, key + 1);
    }
  }
  console.println(ok ? "Access change verified" : "Access change not confirmed. Check syntax and storage.");
}
}  // namespace founderAccess
#endif

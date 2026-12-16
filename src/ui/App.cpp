// Application UI entry point, shared by both backends (selected at build time).
// Placeholder: shows the login form and rejects every attempt until AuthService lands.
// Replace the submit callback with the real service call; the rest of the screen stays.
#include <optional>
#include <string>

#include "hellha/ui/Toolkit.hpp"
#include "hellha/ui/Ui.hpp"

namespace hellha::ui {

int run() {
  auto ui = makeToolkit();

  FormSpec login;
  login.title = "Log in";
  login.subtitle = "Skeleton: login is not implemented yet";
  login.submitLabel = "Log in";
  login.width = 60;
  login.fields = {Field::text("email", "Email", 0, true, "name@company.com"),
                  Field::password("password", "Password")};

  ui->runForm(login, [](const FormValues&) -> std::optional<std::string> {
    return "Login is not implemented in the skeleton.";
  });
  return 0;
}

}  // namespace hellha::ui

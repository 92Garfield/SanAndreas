// Checks the file with the companion's texts, without the game.
// Usage: TipTextTest.exe <file to create for the check>

#include "../TipTexts.h"

#include <windows.h>

#include <cstdio>

namespace {

int failures = 0;

void Check(bool isOk, const char* what) {
    std::printf("%s  %s\n", isOk ? "ok    " : "FAILED", what);
    if (!isOk) ++failures;
}

bool IsSame(const TipText& a, const TipText& b) {
    return a.text == b.text && a.offer == b.offer && a.isOn == b.isOn && a.seconds == b.seconds && a.repeat == b.repeat;
}

} // namespace

int main(int count, char** arguments) {
    if (count < 2) return std::puts("Usage: TipTextTest.exe <file>"), 2;
    const std::string path = arguments[1];
    DeleteFileA(path.c_str());
    const TipTexts texts(path), missing(path + ".missing");
    texts.CreateIfMissing();
    bool areSame = true;
    for (int i = 0; i < TIP_COUNT; ++i) {
        const auto kind = static_cast<TipKind>(i);
        areSame = areSame && IsSame(texts.Load(kind), missing.Load(kind)) && texts.Load(kind).isOn;
    }
    Check(areSame, "the new file has the default texts");

    const auto write = [&](const char* key, const char* value) { WritePrivateProfileStringA("Wanted", key, value, path.c_str()); };
    write("Text", "Run ~ now!");
    write("On", "0");
    write("Seconds", "9999");
    texts.CreateIfMissing();
    const TipText edited = texts.Load(TipKind::Wanted);
    Check(edited.text == "Run - now!" && !edited.isOn, "changes are read, and the file is not overwritten");
    Check(edited.seconds == 60, "numbers are limited");
    write("Text", std::string(2000, 'x').c_str());
    Check(texts.Load(TipKind::Wanted).text.size() == 250, "long texts are cut");
    Check(FillIn("%a% and %a%, %b%", "a", "%a%!") == "%a%! and %a%!, %b%", "values are filled in");
    DeleteFileA(path.c_str());
    std::printf("%d failed\n", failures);
    return failures != 0;
}

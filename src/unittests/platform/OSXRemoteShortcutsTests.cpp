// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "platform/OSXRemoteShortcuts.h"
#include <QTest>

using Policy = deskflow::platform::OSXRemoteShortcuts;

class OSXRemoteShortcutsTests : public QObject
{
  Q_OBJECT
  static constexpr auto control = KeyModifierControl;
  static constexpr auto chord = KeyModifierControl | KeyModifierShift;

private Q_SLOTS:
  void applicationsAndLabels()
  {
    QVERIFY(Policy::acceptsApp("com.openai.codex", true));
    QVERIFY(!Policy::acceptsApp("com.openai.codex", false));
    QVERIFY(Policy::acceptsApp("com.google.antigravity", false));
    QVERIFY(!Policy::acceptsApp("com.google.antigravity", true));
    QVERIFY(!Policy::acceptsApp("com.openai.codex.helper", true));
    QVERIFY(!Policy::acceptsApp("com.apple.Terminal", true));
    QVERIFY(!Policy::acceptsApp("com.apple.Safari", false));
    QVERIFY(Policy::composerLabel("和 Codex 一起工作"));
    QVERIFY(Policy::composerLabel("Work with Codex"));
    QVERIFY(Policy::composerLabel("提出后续变更要求"));
    QVERIFY(!Policy::composerLabel("Terminal input"));
    QVERIFY(!Policy::composerLabel("Search Codex"));
    QVERIFY(!Policy::composerLabel(""));
    QVERIFY(Policy::pickerLabel("AXComboBox", "Search for conversations..."));
    QVERIFY(!Policy::pickerLabel("AXTextArea", "Search for conversations..."));
    QVERIFY(!Policy::pickerLabel("AXComboBox", "Conversations"));
    QVERIFY(!Policy::pickerLabel("AXComboBox", "Search files..."));
  }

  void exactChords()
  {
    QVERIFY(Policy::isDictation('D', chord));
    QVERIFY(Policy::isDictation('d', chord | KeyModifierNumLock));
    QVERIFY(Policy::isDictation('m', control));
    QVERIFY(Policy::isDictation('M', control | KeyModifierCapsLock));
    QVERIFY(!Policy::isDictation('M', chord));
    QVERIFY(!Policy::isDictation('D', control));
    QVERIFY(!Policy::isDictation('d', chord | KeyModifierAlt));
    QVERIFY(!Policy::isDictation('d', chord | KeyModifierSuper));
    QVERIFY(!Policy::isDictation('d', KeyModifierSuper | KeyModifierShift));
    QVERIFY(!Policy::isDictation('m', control | KeyModifierAltGr));
    QVERIFY(!Policy::isDictation(kKeyReturn, control));
  }

  void heldKeyTogglesOnceAndSurvivesFocusChange()
  {
    Policy p;
    int taps = 0;
    auto send = [&] { ++taps; return true; };
    QVERIFY(p.press('D', chord, 32, send));
    QVERIFY(p.press('D', chord, 32, send));
    QVERIFY(p.consumed(32));
    QVERIFY(!p.consumed(31));
    QVERIFY(!p.release(31));
    QCOMPARE(taps, 1);
    QVERIFY(p.release(32));
    QVERIFY(!p.release(32));
    QVERIFY(p.press('D', chord, 32, send));
    QCOMPARE(taps, 2);
    p.clear();
    QVERIFY(!p.consumed(32));
  }

  void failedFocusCheckPassesThrough()
  {
    Policy p;
    QVERIFY(!p.press('m', control, 50, [] { return false; }));
    QVERIFY(!p.release(50));
    QVERIFY(!p.press('m', control, 0, [] { return true; }));
    QVERIFY(!p.press('m', control, 65535, [] { return true; }));
    QVERIFY(!p.press('x', chord, 60, [] { return true; }));
    QVERIFY(!p.consumed(60));
  }

  void onlyDiscreteVerticalWheel()
  {
    QCOMPARE(Policy::wheelSteps(0, 120, 120, 0), 1);
    QCOMPARE(Policy::wheelSteps(0, -240, 120, KeyModifierNumLock), -2);
    QCOMPARE(Policy::wheelSteps(0, -120, 120, control), 0);
    QCOMPARE(Policy::wheelSteps(0, -120, 120, KeyModifierShift), 0);
    QCOMPARE(Policy::wheelSteps(0, 120, 120, KeyModifierAlt), 0);
    QCOMPARE(Policy::wheelSteps(0, 120, 120, KeyModifierSuper), 0);
    QCOMPARE(Policy::wheelSteps(120, 120, 120, 0), 0);
    QCOMPARE(Policy::wheelSteps(0, 60, 120, 0), 0);
    QCOMPARE(Policy::wheelSteps(0, 1200, 120, 0), 0);
  }
};

QTEST_GUILESS_MAIN(OSXRemoteShortcutsTests)
#include "OSXRemoteShortcutsTests.moc"

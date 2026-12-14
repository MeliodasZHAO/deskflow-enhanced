// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once

#include "deskflow/KeyTypes.h"

#include <bitset>
#include <string_view>

namespace deskflow::platform {

// Only remote events delivered to the Mac client pass through this policy.
class OSXRemoteShortcuts
{
public:
  static constexpr KeyModifierMask locks = KeyModifierCapsLock | KeyModifierNumLock | KeyModifierScrollLock;

  static constexpr bool acceptsApp(std::string_view bundle, bool voice)
  {
    return bundle == (voice ? "com.openai.codex" : "com.google.antigravity");
  }

  static constexpr bool composerLabel(std::string_view label)
  {
    // Only accessible names of the main chat composer. Never match a generic
    // editable role (the terminal also exposes a text area).
    constexpr std::string_view names[] = {
        "Work with Codex", "Ask ChatGPT", "Work with ChatGPT", "Ask Codex to do anything", "Do anything",
        "Ask for follow-up changes", "Ask for follow-up changes or @mention agents", "Ask for changes",
        "和 Codex 一起工作", "使用 ChatGPT 工作", "询问 ChatGPT", "随心输入", "提出后续变更要求",
        "要求提供后续变更或 @ 提及智能体", "向 Codex 下达任意指令", "向 Codex 下达任意指令\u200b",
        "可向 Codex 询问任何问题。输入 @ 使用插件或提及文件", "可向 ChatGPT 询问任何问题。输入 @ 使用插件或提及文件"};
    for (auto name : names)
      if (label == name)
        return true;
    return false;
  }

  static constexpr bool pickerLabel(std::string_view role, std::string_view label)
  {
    return role == "AXComboBox" && (label == "Search for conversations..." || label == "Search for conversations…" ||
                                    label == "搜索对话..." || label == "搜索对话…");
  }

  static constexpr bool isDictation(KeyID key, KeyModifierMask mask)
  {
    mask &= ~locks;
    return ((key == 'd' || key == 'D') && mask == (KeyModifierControl | KeyModifierShift)) ||
           ((key == 'm' || key == 'M') && mask == KeyModifierControl);
  }

  static constexpr int wheelSteps(int x, int y, int unit, KeyModifierMask mask)
  {
    if (x != 0 || (mask & ~locks) || unit <= 0 || y % unit != 0)
      return 0;
    // Reject large synthetic scrolls and trackpad fractions.
    const int steps = y / unit;
    return steps >= -8 && steps <= 8 ? steps : 0;
  }

  // A toggle is one complete tap. Keep the physical key suppressed through
  // repeat / key-up even if the focused window changes before release.
  template <typename Send> bool press(KeyID id, KeyModifierMask mask, KeyButton button, Send send)
  {
    if (button == 0 || button >= m_consumed.size())
      return false;
    if (m_consumed[button])
      return true;
    if (!isDictation(id, mask) || !send())
      return false;
    m_consumed.set(button);
    return true;
  }

  bool consumed(KeyButton button) const { return button < m_consumed.size() && m_consumed[button]; }
  bool release(KeyButton button)
  {
    if (!consumed(button))
      return false;
    m_consumed.reset(button);
    return true;
  }
  void clear() { m_consumed.reset(); }

  static bool sendDictation();
  static bool navigatePicker(int steps);

private:
  std::bitset<512> m_consumed;
};

} // namespace deskflow::platform

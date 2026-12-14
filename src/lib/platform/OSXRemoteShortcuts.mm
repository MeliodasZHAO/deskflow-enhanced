// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

#include "platform/OSXRemoteShortcuts.h"

#import <AppKit/NSWorkspace.h>
#import <AppKit/NSRunningApplication.h>
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <memory>

namespace deskflow::platform {
namespace {

// Read only structural accessibility metadata, never AXValue or selected text.
// All references are scoped to the incoming event. No observer or event tap.
using Element = std::unique_ptr<const __AXUIElement, decltype(&CFRelease)>;

id attribute(AXUIElementRef element, CFStringRef name)
{
  if (!element || AXUIElementSetMessagingTimeout(element, 0.015f) != kAXErrorSuccess)
    return nil;
  CFTypeRef value = nullptr;
  if (AXUIElementCopyAttributeValue(element, name, &value) != kAXErrorSuccess)
    return nil;
  return [(id)value autorelease];
}

AXUIElementRef asElement(id value)
{
  return value && CFGetTypeID((CFTypeRef)value) == AXUIElementGetTypeID() ? (AXUIElementRef)value : nullptr;
}

NSString *text(AXUIElementRef element, CFStringRef name)
{
  id value = attribute(element, name);
  return [value isKindOfClass:[NSString class]] ? value : @"";
}

bool composer(AXUIElementRef focus)
{
  NSString *role = text(focus, kAXRoleAttribute);
  if (![role isEqualToString:@"AXTextArea"] && ![role isEqualToString:@"AXTextField"])
    return false;
  NSString *sub = text(focus, kAXSubroleAttribute);
  if ([sub isEqualToString:@"AXSecureTextField"] || [sub isEqualToString:@"AXSearchField"])
    return false;

  id classes = attribute(focus, CFSTR("AXDOMClassList"));
  if ([classes isKindOfClass:[NSArray class]]) {
    for (NSString *name in classes) {
      if (![name isKindOfClass:[NSString class]])
        continue;
      if ([name containsString:@"xterm"] || [name containsString:@"terminal"])
        return false;
    }
  }
  if ([text(focus, CFSTR("AXDOMIdentifier")) isEqualToString:@"prompt-textarea"])
    return true;

  for (auto attr : {kAXDescriptionAttribute, kAXPlaceholderValueAttribute, kAXTitleAttribute}) {
    NSString *label = text(focus, attr);
    if ([label length] == 0)
      continue;
    if (OSXRemoteShortcuts::composerLabel([label UTF8String]))
      return true;
  }
  return false;
}

bool searchBox(AXUIElementRef element)
{
  NSString *role = text(element, kAXRoleAttribute);
  if (![role isEqualToString:@"AXComboBox"])
    return false;
  for (auto name : {kAXDescriptionAttribute, kAXPlaceholderValueAttribute, kAXTitleAttribute}) {
    NSString *label = text(element, name);
    if (OSXRemoteShortcuts::pickerLabel([role UTF8String], [label UTF8String]))
      return true;
  }
  return false;
}

bool picker(AXUIElementRef focus)
{
  // Chromium may expose the active list option instead of the combo box.
  // Only accept the picker where the search and result list are siblings.
  const bool box = searchBox(focus);
  AXUIElementRef branch = focus;
  if (!box) {
    for (int depth = 0; depth < 4 && branch; ++depth) {
      if ([text(branch, kAXRoleAttribute) isEqualToString:@"AXList"])
        break;
      branch = asElement(attribute(branch, kAXParentAttribute));
    }
    if (!branch || ![text(branch, kAXRoleAttribute) isEqualToString:@"AXList"])
      return false;
  }
  auto panel = asElement(attribute(branch, kAXParentAttribute));
  if (!panel)
    return false;
  id children = attribute(panel, kAXChildrenAttribute);
  if (![children isKindOfClass:[NSArray class]] || [children count] > 12)
    return false;
  for (id child in children) {
    auto item = asElement(child);
    if (item && (box ? [text(item, kAXRoleAttribute) isEqualToString:@"AXList"] : searchBox(item)))
      return true;
  }
  return false;
}

bool route(bool voice, int steps)
{
  @autoreleasepool {
    NSWorkspace *workspace = [NSWorkspace sharedWorkspace];
    NSRunningApplication *app = [workspace frontmostApplication];
    NSString *bundle = [app bundleIdentifier];
    if (!bundle || !OSXRemoteShortcuts::acceptsApp([bundle UTF8String], voice))
      return false;
    if (IsSecureEventInputEnabled() || !AXIsProcessTrusted())
      return false;
    // Also honor modifiers on the local keyboard. The incoming packet's mask
    // only describes the remote keyboard.
    constexpr auto modifiers = kCGEventFlagMaskShift | kCGEventFlagMaskControl |
                               kCGEventFlagMaskAlternate | kCGEventFlagMaskCommand;
    if (!voice && (CGEventSourceFlagsState(kCGEventSourceStateCombinedSessionState) & modifiers))
      return false;
    const pid_t pid = [app processIdentifier];
    if (pid <= 0)
      return false;
    Element owner(AXUIElementCreateApplication(pid), CFRelease);
    auto focus = asElement(attribute(owner.get(), kAXFocusedUIElementAttribute));
    if (!focus || !(voice ? composer(focus) : picker(focus)))
      return false;

    const CGKeyCode key = voice ? CGKeyCode(kVK_ANSI_D) : (steps > 0 ? kVK_UpArrow : kVK_DownArrow);
    const CGEventFlags flags = voice ? kCGEventFlagMaskCommand | kCGEventFlagMaskShift
                                     : kCGEventFlagMaskNumericPad | kCGEventFlagMaskSecondaryFn;
    std::unique_ptr<__CGEvent, decltype(&CFRelease)> down(CGEventCreateKeyboardEvent(nullptr, key, true), CFRelease);
    std::unique_ptr<__CGEvent, decltype(&CFRelease)> up(CGEventCreateKeyboardEvent(nullptr, key, false), CFRelease);
    if (!down || !up)
      return false;
    CGEventSetFlags(down.get(), flags);
    CGEventSetFlags(up.get(), flags);
    auto current = asElement(attribute(owner.get(), kAXFocusedUIElementAttribute));
    if (!current || !CFEqual(current, focus) || [[workspace frontmostApplication] processIdentifier] != pid)
      return false;
    // Only the two key events carry the replacement flags. No global modifier
    // transition, so there is no synthetic Command key to release on disconnect.
    for (int i = 0; i < std::abs(steps); ++i) {
      CGEventPostToPid(pid, down.get());
      CGEventPostToPid(pid, up.get());
    }
    return true;
  }
}
} // namespace

bool OSXRemoteShortcuts::sendDictation()
{
  return route(true, 1);
}

bool OSXRemoteShortcuts::navigatePicker(int steps)
{
  return route(false, steps);
}
} // namespace deskflow::platform

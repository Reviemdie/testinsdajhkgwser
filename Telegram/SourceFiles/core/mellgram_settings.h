/*
This file is part of MellGram,
a custom fork of Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {
class GenericBox;
} // namespace Ui

namespace MellGram {

void Init();
void ApplyCaptureProtection();

[[nodiscard]] bool HideFromCapture();
void SetHideFromCapture(bool value);

void FillSettingsBox(not_null<Ui::GenericBox*> box);

} // namespace MellGram

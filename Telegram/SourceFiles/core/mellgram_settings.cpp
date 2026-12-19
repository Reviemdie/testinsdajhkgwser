/*
This file is part of MellGram,
a custom fork of Telegram Desktop.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/mellgram_settings.h"

#include "lang/lang_keys.h"
#include "settings.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QEvent>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>

#ifdef Q_OS_WIN
#include <windows.h>
#ifndef WDA_NONE
#define WDA_NONE 0x00000000
#endif
#ifndef WDA_MONITOR
#define WDA_MONITOR 0x00000001
#endif
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#endif // Q_OS_WIN

namespace MellGram {
namespace {

constexpr auto kSettingsFileName = "mellgram_settings.json";
constexpr auto kKeyHideFromCapture = "hide_from_capture";

struct State {
	bool initialized = false;
	bool hideFromCapture = false;
};

State &GlobalState() {
	static State instance;
	return instance;
}

QString SettingsPath() {
	return cWorkingDir() + QString::fromLatin1(kSettingsFileName);
}

void LoadSettings() {
	auto &state = GlobalState();
	QFile file(SettingsPath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(file.readAll());
	if (!doc.isObject()) {
		return;
	}
	const auto obj = doc.object();
	state.hideFromCapture = obj.value(QLatin1String(kKeyHideFromCapture))
		.toBool(false);
}

void SaveSettings() {
	const auto &state = GlobalState();
	QDir().mkpath(cWorkingDir());
	QFile file(SettingsPath());
	if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		return;
	}
	QJsonObject obj;
	obj.insert(QLatin1String(kKeyHideFromCapture), state.hideFromCapture);
	file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}

void ApplyAffinityToWindow(QWindow *window, bool hide) {
#ifdef Q_OS_WIN
	if (!window || !window->isTopLevel() || !window->handle()) {
		return;
	}
	const auto hwnd = reinterpret_cast<HWND>(window->winId());
	if (!hwnd) {
		return;
	}
	const DWORD affinity = hide ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE;
	if (!SetWindowDisplayAffinity(hwnd, affinity) && hide) {
		// Fallback for Windows versions older than 10 2004 (build 19041).
		SetWindowDisplayAffinity(hwnd, WDA_MONITOR);
	}
#else
	Q_UNUSED(window);
	Q_UNUSED(hide);
#endif // Q_OS_WIN
}

class CaptureProtectionFilter final : public QObject {
public:
	explicit CaptureProtectionFilter(QObject *parent = nullptr)
	: QObject(parent) {
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (!GlobalState().hideFromCapture) {
			return QObject::eventFilter(watched, event);
		}
		const auto type = event->type();
		if (type == QEvent::Show
			|| type == QEvent::WinIdChange
			|| type == QEvent::Expose
			|| type == QEvent::PlatformSurface) {
			if (const auto window = qobject_cast<QWindow*>(watched)) {
				ApplyAffinityToWindow(window, true);
			} else if (const auto widget = qobject_cast<QWidget*>(watched)) {
				if (widget->isWindow()) {
					ApplyAffinityToWindow(widget->windowHandle(), true);
				}
			}
		}
		return QObject::eventFilter(watched, event);
	}
};

} // namespace

void Init() {
	auto &state = GlobalState();
	if (state.initialized) {
		return;
	}
	state.initialized = true;
	LoadSettings();
	if (const auto app = QCoreApplication::instance()) {
		app->installEventFilter(new CaptureProtectionFilter(app));
	}
	ApplyCaptureProtection();
}

void ApplyCaptureProtection() {
	const auto hide = GlobalState().hideFromCapture;
	const auto windows = QGuiApplication::topLevelWindows();
	for (auto *window : windows) {
		ApplyAffinityToWindow(window, hide);
	}
}

bool HideFromCapture() {
	return GlobalState().hideFromCapture;
}

void SetHideFromCapture(bool value) {
	auto &state = GlobalState();
	if (state.hideFromCapture == value) {
		return;
	}
	state.hideFromCapture = value;
	SaveSettings();
	ApplyCaptureProtection();
}

void FillSettingsBox(not_null<Ui::GenericBox*> box) {
	box->setTitle(rpl::single(u"Настройки MellGram"_q));

	const auto container = box->verticalLayout();
	const auto hideToggle = container->add(
		object_ptr<Ui::SettingsButton>(
			container,
			rpl::single(u"Скрывать от демонстрации экрана"_q),
			st::settingsButtonNoIcon));
	hideToggle->toggleOn(rpl::single(HideFromCapture()));
	hideToggle->toggledChanges(
	) | rpl::on_next([=](bool checked) {
		SetHideFromCapture(checked);
	}, hideToggle->lifetime());

	Ui::AddDividerText(
		container,
		rpl::single(
			u"Скрывает все окна MellGram в Discord, OBS, Zoom "
			u"и на скриншотах Windows 10/11. "
			u"На твоём мониторе всё отображается обычно."_q));

	box->addButton(tr::lng_close(), [=] {
		box->closeBox();
	});
}

} // namespace MellGram

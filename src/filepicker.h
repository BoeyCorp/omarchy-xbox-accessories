#pragma once

#include <QObject>
#include <QUrl>

// Open and save dialogs for profile files. The app uses the portal picker;
// tests inject a fake that answers at once. The split follows Omacut (MIT,
// David Heinemeier Hansson).
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    virtual void openProfile() = 0;
    virtual void saveProfile(const QString &suggestedName) = 0;

signals:
    void openSelected(const QUrl &url);
    void saveSelected(const QUrl &url);
    void failed(const QString &message);
};

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSharedMemory>
#include <QSystemSemaphore>
#include <QTimer>

namespace Ui {
class MainWindow;
}

struct SharedMemory {
    char message[256];
    bool messageAvailable;
    int senderID;
    bool user2Connected;  // Added to track if User 2 is connected
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void sendMessage();
    void checkForMessages();
    void onConnectClicked();
    void onUserRoleChanged(int index);

private:
    Ui::MainWindow *ui;
    QSharedMemory *sharedMemory;
    QSystemSemaphore *semaphore1;
    QSystemSemaphore *semaphore2;
    int userID;
    SharedMemory *smStruct;
    QTimer *timer;
    bool isConnected;
    bool user2ConnectedLogged;  // Track if we've logged User 2's connection

    void initializeSharedMemory();
    void cleanup();
    void updateUI();
    void logMessage(const QString &message);
    void sendSystemMessage(const QString &message);
};

#endif

#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QDateTime>
#include <QScrollBar>
#include <QThread>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , sharedMemory(nullptr)
    , semaphore1(nullptr)
    , semaphore2(nullptr)
    , userID(-1)
    , smStruct(nullptr)
    , timer(new QTimer(this))
    , isConnected(false)
    , user2ConnectedLogged(false)
{
    ui->setupUi(this);

    // Setup UI connections
    connect(ui->connectButton, &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(ui->sendButton, &QPushButton::clicked, this, &MainWindow::sendMessage);
    connect(ui->messageEdit, &QLineEdit::returnPressed, this, &MainWindow::sendMessage);
    connect(ui->userRoleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onUserRoleChanged);

    // Setup timer for checking messages
    connect(timer, &QTimer::timeout, this, &MainWindow::checkForMessages);

    // Setup user role dropdown
    ui->userRoleCombo->addItem("User 1 (Creator)");
    ui->userRoleCombo->addItem("User 2 (Joiner)");
    ui->userRoleCombo->setCurrentIndex(0);

    // Initial UI state
    updateUI();

    logMessage("Ready to connect. Select your user role and click 'Connect'.");
}

MainWindow::~MainWindow()
{
    cleanup();
    delete ui;
}

void MainWindow::onUserRoleChanged(int index)
{
    // When user changes role, update the status
    QString role = (index == 0) ? "User 1 (Creator)" : "User 2 (Joiner)";
    logMessage("Selected role: " + role);
}

void MainWindow::onConnectClicked()
{
    userID = ui->userRoleCombo->currentIndex();

    if (userID == 0) {
        logMessage("Setting up as User 1 (Creator)...");
        setWindowTitle("Shared Memory Chat - User 1");
    } else {
        logMessage("Setting up as User 2 (Joiner)...");
        setWindowTitle("Shared Memory Chat - User 2");
    }

    initializeSharedMemory();
}

void MainWindow::initializeSharedMemory()
{
    sharedMemory = new QSharedMemory("ChatMemory");

    if (userID == 0) {
        // User 1 creates everything
        if (!sharedMemory->create(sizeof(SharedMemory))) {
            logMessage("Error: Could not create shared memory! Maybe User 1 is already running.");
            delete sharedMemory;
            sharedMemory = nullptr;
            return;
        }

        // Initialize shared memory
        sharedMemory->lock();
        smStruct = static_cast<SharedMemory*>(sharedMemory->data());
        if (smStruct) {
            memset(smStruct->message, 0, 256);
            smStruct->messageAvailable = false;
            smStruct->senderID = -1;
            smStruct->user2Connected = false;
        }
        sharedMemory->unlock();

        // Create semaphores
        semaphore1 = new QSystemSemaphore("ChatSem1", 1);
        semaphore2 = new QSystemSemaphore("ChatSem2", 0);

        logMessage("✓ Shared memory and semaphores created successfully!");
        logMessage("Waiting for User 2 to connect...");

    } else {
        // User 2 attaches to existing
        logMessage("Connecting to User 1...");

        for (int i = 0; i < 10; i++) {
            if (sharedMemory->attach()) {
                break;
            }
            logMessage(QString("Attempt %1: Waiting for User 1...").arg(i + 1));
            QThread::msleep(500);
        }

        if (!sharedMemory->isAttached()) {
            logMessage("❌ Error: Could not connect to User 1!");
            logMessage("Make sure User 1 is running first.");
            delete sharedMemory;
            sharedMemory = nullptr;
            return;
        }

        // Open semaphores
        semaphore1 = new QSystemSemaphore("ChatSem1", 0);
        semaphore2 = new QSystemSemaphore("ChatSem2", 0);

        // Mark User 2 as connected in shared memory
        sharedMemory->lock();
        smStruct = static_cast<SharedMemory*>(sharedMemory->data());
        if (smStruct) {
            smStruct->user2Connected = true;
        }
        sharedMemory->unlock();

        // Send connection notification
        sendSystemMessage("User 2 has connected!");

        logMessage("✓ Connected to User 1 successfully!");
    }

    // Get pointer to shared data
    sharedMemory->lock();
    smStruct = static_cast<SharedMemory*>(sharedMemory->data());
    sharedMemory->unlock();

    if (!smStruct) {
        logMessage("❌ Error: Could not access shared memory!");
        cleanup();
        return;
    }

    isConnected = true;
    user2ConnectedLogged = false;
    updateUI();
    timer->start(100); // Check for messages every 100ms

    logMessage("✓ Ready to chat!");

    if (userID == 0) {
        logMessage("You are User 1. Type 'User 1' has joined the chat.");
    } else {
        logMessage("You are User 2. Type 'User 2' has joined the chat.");
    }
}

void MainWindow::sendSystemMessage(const QString &message)
{
    if (!isConnected || !smStruct) return;

    sharedMemory->lock();

    QByteArray bytes = message.toUtf8();
    strncpy(smStruct->message, bytes.constData(), 255);
    smStruct->message[255] = '\0';
    smStruct->messageAvailable = true;
    smStruct->senderID = userID;

    sharedMemory->unlock();

    // Signal the other user
    if (userID == 0) {
        if (semaphore2) semaphore2->release();
    } else {
        if (semaphore1) semaphore1->release();
    }
}

void MainWindow::sendMessage()
{
    if (!isConnected || !smStruct) {
        logMessage("Not connected yet!");
        return;
    }

    QString message = ui->messageEdit->text().trimmed();
    if (message.isEmpty()) return;

    sendSystemMessage(message);

    // Display own message
    logMessage("You: " + message);
    ui->messageEdit->clear();
}

void MainWindow::checkForMessages()
{
    if (!isConnected || !smStruct) return;

    sharedMemory->lock();

    // Check if User 2 connected (for User 1 only)
    if (userID == 0 && smStruct->user2Connected && !user2ConnectedLogged) {
        logMessage("✓ User 2 has connected to the chat!");
        user2ConnectedLogged = true;
    }

    if (smStruct->messageAvailable && smStruct->senderID != userID) {
        // Try to acquire semaphore
        bool acquired = false;
        if (userID == 0) {
            if (semaphore1) acquired = semaphore1->acquire();
        } else {
            if (semaphore2) acquired = semaphore2->acquire();
        }

        if (acquired) {
            // Display received message
            QString received = QString::fromUtf8(smStruct->message);
            logMessage("User " + QString::number(smStruct->senderID + 1) + ": " + received);

            // Reset flag
            smStruct->messageAvailable = false;
        }
    }

    sharedMemory->unlock();
}

void MainWindow::cleanup()
{
    if (timer) {
        timer->stop();
    }

    if (sharedMemory) {
        if (sharedMemory->isAttached()) {
            sharedMemory->detach();
        }
        delete sharedMemory;
        sharedMemory = nullptr;
    }

    if (semaphore1) {
        delete semaphore1;
        semaphore1 = nullptr;
    }

    if (semaphore2) {
        delete semaphore2;
        semaphore2 = nullptr;
    }

    smStruct = nullptr;
    isConnected = false;
    updateUI();
}

void MainWindow::logMessage(const QString &message)
{
    QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    QString logEntry = "[" + timestamp + "] " + message;

    ui->chatText->append(logEntry);

    // Auto-scroll
    QScrollBar *scrollbar = ui->chatText->verticalScrollBar();
    scrollbar->setValue(scrollbar->maximum());
}

void MainWindow::updateUI()
{
    bool canChat = isConnected;

    ui->connectButton->setEnabled(!isConnected);
    ui->userRoleCombo->setEnabled(!isConnected);
    ui->sendButton->setEnabled(canChat);
    ui->messageEdit->setEnabled(canChat);

    if (isConnected) {
        ui->statusLabel->setText("Connected as User " + QString::number(userID + 1));
        ui->statusLabel->setStyleSheet("color: green; font-weight: bold;");
    } else {
        ui->statusLabel->setText("Not Connected");
        ui->statusLabel->setStyleSheet("color: red; font-weight: bold;");
    }
}

#include "checkerswidget.h"
#include "ui_checkerswidget.h"
#include "bwidget.h"
#include "board.h"
#include "ai_player.h"
#include "qflowlayout.h"
#include "searchwidget.h"
#include "dispatcher.h"

#include <QApplication>
#include <QSlider>
#include <QStyle>
#include <QRandomGenerator>
#include <QPropertyAnimation>

// Pastille assortie au rendu des pièces (dégradé radial + liseré)
static QPixmap discPixmap(const QColor& color, int size = 14)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    const bool darkPiece = color.value() < 100;
    const QColor lightTone = darkPiece ? QColor(90, 90, 95) : color.lighter(108);
    const QColor darkTone  = darkPiece ? QColor(18, 18, 22) : color.darker(118);

    QRadialGradient g(QPointF(size * 0.35, size * 0.35), size * 0.95);
    g.setColorAt(0.0, lightTone);
    g.setColorAt(1.0, darkTone);

    p.setPen(QPen(QColor(0, 0, 0, 120), 1));
    p.setBrush(g);
    p.drawEllipse(QRectF(1, 1, size - 2, size - 2));
    return pm;
}

checkersWidget::checkersWidget(QWidget *parent)
    : TWidget(parent)
    , ui(new Ui::checkersWidget)
{
    ui->setupUi(this);
    setWindowTitle("Jeu de Dames");

    QFlowLayout *flowLayout = new QFlowLayout(ui->boardContainer);
    flowLayout->setContentsMargins(1, 1, 1, 1);
    ui->boardContainer->setLayout(flowLayout);

    m_Board = new Board(Board::ratio::r10x10, ui->boardContainer);
    flowLayout->addWidget(m_Board);

    // Dégradé bois chaud, assorti au plateau de dames
    QLinearGradient gradient(0, 0, 1, 1);
    gradient.setCoordinateMode(QGradient::ObjectMode);
    gradient.setColorAt(0.0, QColor(74, 46, 32));   // noyer clair
    gradient.setColorAt(0.5, QColor(48, 28, 18));   // brun profond
    gradient.setColorAt(1.0, QColor(24, 13, 8));    // ombre
    setBackgroundGradient(gradient);
    setEnableBackground(true);
    initbWidget();

    // --- Connexions du jeu ---

    connect(m_Board, &Board::playerChanged, this, &checkersWidget::onPlayerChanged);
    connect(m_Board, &Board::pieceCaptured, this, [this](Piece*){ updatePieceCounts(); });

    connect(ui->difficultySlider, &QSlider::valueChanged, this, [this](int value){
        if(m_AIPlayer) {
            m_AIPlayer->setDifficulty(value);
        }
        if(m_AIPlayer_2) {
            m_AIPlayer_2->setDifficulty(value);
        }
        ui->difficultyLabel->setText(QString("Difficulté : %1").arg(value));
    });

    // Recommencer relance le mode en cours (le mode est persistant)
    connect(ui->restartButton, &QPushButton::clicked, this, &checkersWidget::restartCurrentMode);

    connect(ui->pvpButton, &QPushButton::clicked, this, &checkersWidget::startPvP);
    connect(ui->pveButton, &QPushButton::clicked, this, &checkersWidget::startPvE);
    connect(ui->eveButton, &QPushButton::clicked, this, &checkersWidget::startEvE);

    // Mode en ligne : SearchWidget intégré dans bwidget_3,
    // les joueurs trouvés s'affichent dans la liste déroulante en dessous
    m_sWidget = new SearchWidget(ui->bwidget_3);
    ui->onlineLayout->insertWidget(1, m_sWidget);

    connect(m_sWidget, &SearchWidget::searchStarted, this, [this]() {
        ui->notifLabel->setText("Recherche d'un adversaire en ligne...");
    });
    connect(m_sWidget, &SearchWidget::searchFailed, this, [this]() {
        ui->notifLabel->setText("Aucun adversaire trouvé. Réessayez.");
    });

    connect(m_sWidget, &SearchWidget::foundOpponent, this, [this](QString ip, quint16 port) {
        ui->notifLabel->setText(QString("Joueur trouvé : %1").arg(ip.isEmpty() ? "en attente d'un adversaire" : ip));

        QPushButton* playerEntry = new QPushButton(
            ip.isEmpty() ? QString("Héberger (port %1)").arg(port)
                         : QString("%1:%2").arg(ip).arg(port),
            ui->playersContainer);

        // Insérer avant le spacer de fin de liste
        ui->playersListLayout->insertWidget(ui->playersListLayout->count() - 1, playerEntry);

        connect(playerEntry, &QPushButton::clicked, this, [this, ip, port]() {
            m_Board->setInvertedColors(false);
            restart();
            m_mode = GameMode::None; // partie en ligne : pas de relance auto d'un mode local
            updateModeButtons();
            m_Board->setMoveAnimationDuration(250);
            setupNetworkPlayer(ip, port);
            ui->notifLabel->setText(ip.isEmpty() ? "En attente de connexion de l'adversaire..."
                                                 : QString("Connexion à %1...").arg(ip));
        });
    });

    // Garder la superposition de fin de partie alignée lors des redimensionnements
    connect(this, &TWidget::resizing, this, [this]{
        if (m_overlayDim) m_overlayDim->setGeometry(rect());
        if (m_overlayPanel) {
            const QSize endSize(qMin(460, width() - 80), qMin(280, height() - 80));
            m_overlayPanel->setGeometry(QRect(QPoint((width() - endSize.width()) / 2,
                                                     (height() - endSize.height()) / 2), endSize));
        }
    });

    updatePieceCounts();
    updateSwatches();
}

checkersWidget::~checkersWidget()
{
    delete ui;
}

void checkersWidget::handleCalculatedMove(int fR, int fC, int tR, int tC)
{
    m_Board->movePiece(m_Board->pieceAt(fR, fC), tR, tC);
}

void checkersWidget::handleMoveReceived(int fR, int fC, int tR, int tC)
{
    m_Board->setDisabled(false);
    m_Board->movePiece(m_Board->pieceAt(fR, fC), tR, tC, true); // silencieux pour ne pas changer de tour deux fois
}

void checkersWidget::setupNetworkPlayer(QString ip, quint16 port)
{
    if (m_dispatcher) {
        m_dispatcher->quit();
        m_dispatcher->wait();
        delete m_dispatcher;
        m_dispatcher = nullptr;
    }

    // ip vide => serveur sur (port + 1) ; ip définie => client vers ip:(port + 1)
    m_dispatcher = new Dispatcher(ip, port, this);
    m_dispatcher->start();

    connect(m_dispatcher, &Dispatcher::move,
            this, &checkersWidget::handleMoveReceived,
            Qt::UniqueConnection);

    connect(m_dispatcher, &Dispatcher::connected, this, [this]() {
        ui->notifLabel->setText("Adversaire connecté. La partie peut commencer !");
        ui->playerLabel_2->setText("Adversaire (en ligne)");
    });

    connect(m_dispatcher, &Dispatcher::errorOccurred, this, [this](const QString& e) {
        ui->notifLabel->setText(QString("Erreur réseau : %1").arg(e));
    });
}

void checkersWidget::onPlayerChanged(Piece::player newPlayer)
{
    QString playerStr = (newPlayer == Piece::p1) ? ui->playerLabel_1->text()
                                                 : ui->playerLabel_2->text();
    ui->notifLabel->setText(QString("Au tour de : %1").arg(playerStr));

    // Indiquer le joueur actif dans les panneaux
    const QString activeStyle   = QStringLiteral("color:#e8c87a;");
    const QString inactiveStyle = QString();
    ui->playerLabel_1->setStyleSheet(newPlayer == Piece::p1 ? activeStyle : inactiveStyle);
    ui->playerLabel_2->setStyleSheet(newPlayer == Piece::p2 ? activeStyle : inactiveStyle);

    // Synchroniser les IA
    if (m_AIPlayer)
        m_AIPlayer->setTurn(newPlayer == m_AIPlayer->getPlayer());

    if (m_AIPlayer_2)
        m_AIPlayer_2->setTurn(newPlayer == m_AIPlayer_2->getPlayer());

    if (m_dispatcher) {
        // Envoyer le coup et bloquer le plateau jusqu'à la réponse de l'adversaire
        m_dispatcher->sendData(m_Board->lastMove());
        m_Board->setDisabled(true);
    }

    updatePieceCounts();
    checkGameOver();
}

void checkersWidget::updatePieceCounts()
{
    int p1Count = 0;
    int p2Count = 0;
    for (int row = 0; row < m_Board->getRows(); ++row) {
        for (int col = 0; col < m_Board->getCols(); ++col) {
            Piece* piece = m_Board->pieceAt(row, col);
            if (!piece) continue;
            if (piece->Player() == Piece::p1) ++p1Count;
            else if (piece->Player() == Piece::p2) ++p2Count;
        }
    }
    ui->pieceCountLabel_1->setText(QString("Pions : %1").arg(p1Count));
    ui->pieceCountLabel_2->setText(QString("Pions : %1").arg(p2Count));
}

void checkersWidget::checkGameOver()
{
    if (m_Board->isGameOver()) {
        Piece::player winner = m_Board->winner();
        QString winnerStr = (winner == Piece::p1) ? ui->playerLabel_1->text()
                                                  : ui->playerLabel_2->text();

        showGameOver(QString("Victoire de %1 !").arg(winnerStr));
    }
}

// Superposition de fin de partie : un panneau en verre dépoli part de la barre
// de notification et grandit jusqu'au centre de la fenêtre — même effet que le
// zoomTo de QFlowLayout, sans toucher à la disposition.
void checkersWidget::showGameOver(const QString& message)
{
    if (m_overlayPanel) return;

    // Geler la partie derrière la superposition
    if (m_AIPlayer)   m_AIPlayer->setTurn(false);
    if (m_AIPlayer_2) m_AIPlayer_2->setTurn(false);
    ui->notifLabel->setText("Partie terminée.");

    // Voile sombre — bloque aussi les clics vers le plateau
    m_overlayDim = new QWidget(this);
    m_overlayDim->setAttribute(Qt::WA_StyledBackground);
    m_overlayDim->setStyleSheet("background: rgba(0, 0, 0, 0.45);");
    m_overlayDim->setGeometry(rect());
    m_overlayDim->show();

    m_overlayPanel = new bWidget(this);
    m_overlayPanel->setTheme(bWidget::Theme::Light);
    m_overlayPanel->setBlurMode(bWidget::BlurMode::Stack);
    m_overlayPanel->setBlurRadius(130);
    m_overlayPanel->setTranslucency(0.35);
    m_overlayPanel->setNoiseLevel(0.05);
    m_overlayPanel->setBorderRadius(30);
    m_overlayPanel->setTintColor(QColor(102, 71, 45, 200));

    auto* layout = new QVBoxLayout(m_overlayPanel);
    layout->setContentsMargins(30, 26, 30, 26);
    layout->setSpacing(12);

    auto* title = new QLabel("PARTIE TERMINÉE", m_overlayPanel);
    title->setObjectName("overlayTitle");
    title->setAlignment(Qt::AlignCenter);

    auto* result = new QLabel(message, m_overlayPanel);
    result->setObjectName("overlayResult");
    result->setAlignment(Qt::AlignCenter);
    result->setWordWrap(true);

    auto* replayButton = new QPushButton("Rejouer", m_overlayPanel);
    auto* changeButton = new QPushButton("Changer de mode", m_overlayPanel);
    auto* quitButton   = new QPushButton("Quitter", m_overlayPanel);

    auto* buttonsLayout = new QHBoxLayout();
    buttonsLayout->addStretch();
    buttonsLayout->addWidget(replayButton);
    buttonsLayout->addWidget(changeButton);
    buttonsLayout->addWidget(quitButton);
    buttonsLayout->addStretch();

    layout->addStretch();
    layout->addWidget(title);
    layout->addWidget(result);
    layout->addStretch();
    layout->addLayout(buttonsLayout);

    connect(replayButton, &QPushButton::clicked, this, [this]{
        hideGameOver();
        restartCurrentMode();
    });
    connect(changeButton, &QPushButton::clicked, this, [this]{
        hideGameOver();
        m_mode = GameMode::None;
        updateModeButtons();
        restart();
        ui->notifLabel->setText("Choisissez un mode de jeu pour commencer.");
    });
    connect(quitButton, &QPushButton::clicked, qApp, &QCoreApplication::quit);

    // Départ : la barre de notification ; arrivée : panneau centré
    const QRect startRect(ui->bwidget_1->mapTo(this, QPoint(0, 0)), ui->bwidget_1->size());
    const QSize endSize(qMin(460, width() - 80), qMin(280, height() - 80));
    const QRect endRect(QPoint((width() - endSize.width()) / 2,
                               (height() - endSize.height()) / 2), endSize);

    m_overlayPanel->setGeometry(startRect);
    m_overlayPanel->show();
    m_overlayPanel->raise();
    // Premier rendu du flou immédiat : sans cela le panneau reste une couleur
    // unie pendant l'animation (le timer de rafraîchissement est sans cesse
    // repoussé par les moveEvent successifs).
    m_overlayPanel->refreshBackground();

    auto* anim = new QPropertyAnimation(m_overlayPanel, "geometry", this);
    anim->setStartValue(startRect);
    anim->setEndValue(endRect);
    anim->setDuration(2000);
    anim->setEasingCurve(QEasingCurve::Linear);
    connect(anim, &QPropertyAnimation::finished, this, [this]{
        // Flou final net, calculé sur la géométrie définitive
        if (m_overlayPanel) m_overlayPanel->refreshBackground();
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void checkersWidget::hideGameOver()
{
    if (!m_overlayPanel) return;

    bWidget* panel = m_overlayPanel;
    m_overlayPanel = nullptr;
    if (m_overlayDim) { m_overlayDim->deleteLater(); m_overlayDim = nullptr; }

    // Animation inverse : le panneau se replie vers la barre de notification
    const QRect endRect(ui->bwidget_1->mapTo(this, QPoint(0, 0)), ui->bwidget_1->size());
    auto* anim = new QPropertyAnimation(panel, "geometry", this);
    anim->setStartValue(panel->geometry());
    anim->setEndValue(endRect);
    anim->setDuration(450);
    anim->setEasingCurve(QEasingCurve::InCubic);
    connect(anim, &QPropertyAnimation::finished, panel, &QObject::deleteLater);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// Pastilles de couleur des camps (suivent l'inversion des couleurs en PvE)
void checkersWidget::updateSwatches()
{
    const QColor p1Color = m_Board->invertedColors() ? QColor(Qt::black) : QColor(Qt::white);
    const QColor p2Color = m_Board->invertedColors() ? QColor(Qt::white) : QColor(Qt::black);
    ui->swatchLabel_1->setPixmap(discPixmap(p1Color));
    ui->swatchLabel_2->setPixmap(discPixmap(p2Color));
}

// Surligne le bouton du mode de jeu actif
void checkersWidget::updateModeButtons()
{
    const QPair<QPushButton*, GameMode> modes[] = {
        { ui->pvpButton, GameMode::PvP },
        { ui->pveButton, GameMode::PvE },
        { ui->eveButton, GameMode::EvE },
    };
    for (const auto& [button, mode] : modes) {
        button->setProperty("activeMode", m_mode == mode);
        button->style()->unpolish(button);
        button->style()->polish(button);
    }
}

// Relance une partie dans le mode en cours (Recommencer / fin de partie)
void checkersWidget::restartCurrentMode()
{
    switch (m_mode) {
    case GameMode::PvP: startPvP(); break;
    case GameMode::PvE: startPvE(); break;
    case GameMode::EvE: startEvE(); break;
    default:
        restart();
        ui->notifLabel->setText("Choisissez un mode de jeu pour commencer.");
        break;
    }
}

// Joueur vs Joueur — les Blancs ouvrent, conformément aux règles
void checkersWidget::startPvP()
{
    m_Board->setInvertedColors(false);
    restart();
    m_mode = GameMode::PvP;
    updateModeButtons();
    m_Board->setGamePlayMode(Board::PvP);
    m_Board->setMoveAnimationDuration(250);

    ui->playerLabel_1->setText("Joueur 1 (Blanc)");
    ui->playerLabel_2->setText("Joueur 2 (Noir)");

    m_Board->startGame(Piece::p1);
    onPlayerChanged(Piece::p1);
    ui->notifLabel->setText("Joueur vs Joueur. Au tour du Joueur 1 (Blanc).");
}

// Joueur vs IA : le joueur joue toujours en bas (p2), l'IA toujours en haut (p1).
// Le tirage au sort décide seulement qui a les Blancs — et les Blancs ouvrent.
// Si le joueur ouvre, les couleurs sont inversées (bas = blanc, haut = noir).
void checkersWidget::startPvE()
{
    const bool aiStarts = QRandomGenerator::global()->bounded(2) == 1;

    m_Board->setInvertedColors(!aiStarts); // pris en compte par le restart() ci-dessous
    restart();
    m_mode = GameMode::PvE;
    updateModeButtons();
    m_Board->setGamePlayMode(Board::PvE);
    m_Board->setMoveAnimationDuration(250);

    m_AIPlayer = new AIPlayer(m_Board, Piece::p1, 9, this);
    m_AIPlayer->setDifficulty(ui->difficultySlider->value());

    connect(m_AIPlayer, &AIPlayer::moveCalculated, this, &checkersWidget::handleCalculatedMove, Qt::UniqueConnection);
    connect(m_AIPlayer, &AIPlayer::thinkingStarted, this, [this]{
        ui->notifLabel->setText("L'IA réfléchit…");
    });

    ui->playerLabel_1->setText(aiStarts ? "IA (Blanc)" : "IA (Noir)");
    ui->playerLabel_2->setText(aiStarts ? "Joueur (Noir)" : "Joueur (Blanc)");

    // Le camp blanc ouvre la partie
    const Piece::player firstPlayer = aiStarts ? Piece::p1 : Piece::p2;
    m_Board->startGame(firstPlayer);
    onPlayerChanged(firstPlayer); // synchronise le tour de l'IA et l'indicateur
    ui->notifLabel->setText(aiStarts
        ? "Joueur vs IA. L'IA (Blanc) commence, vous jouez les Noirs."
        : "Joueur vs IA. À vous d'ouvrir, vous jouez les Blancs (en bas).");
}

// IA vs IA — animation plus lente pour suivre la partie confortablement
void checkersWidget::startEvE()
{
    m_Board->setInvertedColors(false);
    restart();
    m_mode = GameMode::EvE;
    updateModeButtons();
    m_Board->setGamePlayMode(Board::EvE);
    m_Board->setMoveAnimationDuration(600);

    m_AIPlayer = new AIPlayer(m_Board, Piece::p1, 9, this);
    m_AIPlayer_2 = new AIPlayer(m_Board, Piece::p2, 9, this);

    m_AIPlayer->setDifficulty(ui->difficultySlider->value());
    m_AIPlayer_2->setDifficulty(ui->difficultySlider->value());

    connect(m_AIPlayer, &AIPlayer::moveCalculated, this, &checkersWidget::handleCalculatedMove, Qt::UniqueConnection);
    connect(m_AIPlayer_2, &AIPlayer::moveCalculated, this, &checkersWidget::handleCalculatedMove, Qt::UniqueConnection);
    connect(m_AIPlayer, &AIPlayer::thinkingStarted, this, [this]{
        ui->notifLabel->setText("L'IA 1 (Blanc) réfléchit…");
    });
    connect(m_AIPlayer_2, &AIPlayer::thinkingStarted, this, [this]{
        ui->notifLabel->setText("L'IA 2 (Noir) réfléchit…");
    });

    ui->playerLabel_1->setText("IA 1 (Blanc)");
    ui->playerLabel_2->setText("IA 2 (Noir)");

    m_Board->startGame(Piece::p1);
    onPlayerChanged(Piece::p1); // donne le tour à l'IA 1
    ui->notifLabel->setText("IA vs IA. La partie démarre...");
}

void checkersWidget::restart()
{
    if(m_dispatcher) { delete m_dispatcher; m_dispatcher = nullptr; }
    if(m_AIPlayer) { m_AIPlayer->stop(); delete m_AIPlayer; m_AIPlayer = nullptr; }
    if(m_AIPlayer_2) { m_AIPlayer_2->stop(); delete m_AIPlayer_2; m_AIPlayer_2 = nullptr; }

    m_Board->setDisabled(false);
    m_Board->clearBoard();
    m_Board->setCurrentPlayer(Piece::player::None);

    ui->playerLabel_1->setText("Joueur 1 (Blanc)");
    ui->playerLabel_2->setText("Joueur 2 (Noir)");
    ui->playerLabel_1->setStyleSheet(QString());
    ui->playerLabel_2->setStyleSheet(QString());
    ui->notifLabel->setText("Nouvelle partie commencée. Au tour du Joueur 1 (Blanc).");
    updatePieceCounts();
    updateSwatches();
}

void checkersWidget::initbWidget()
{
    const QList<bWidget*> panels {
        ui->bwidget_1, ui->bwidget_2, ui->bwidget_3, ui->bwidget_4, ui->bwidget_5
    };
    for (bWidget* panel : panels) {
        panel->setTheme(bWidget::Theme::Light);
        panel->setBlurMode(bWidget::BlurMode::Stack);
        panel->setCornerStyle(bWidget::CornerStyle::Default);
        panel->setBlurRadius(130);
        panel->setTranslucency(0.4);
        panel->setNoiseLevel(0.08);
        panel->setBorderRadius(30);
    }
    ui->bwidget_1->setBorderRadius(20);
    ui->bwidget_5->setBorderRadius(20);
    ui->bwidget_4->setBorderRadius(20);

    // Style moderne des contrôles, accordé au fond bois
    setStyleSheet(QStringLiteral(R"(
        QLabel { color: #f3ead9; background: transparent; border: none; }
        QLabel#playerLabel_1, QLabel#playerLabel_2 { font-size: 15px; font-weight: 600; }
        QLabel#pieceCountLabel_1, QLabel#pieceCountLabel_2 { font-size: 12px; color: #d8c9b0; }
        QLabel#notifLabel { font-size: 14px; }
        QLabel#overlayTitle {
            font-size: 12px;
            font-weight: 600;
            letter-spacing: 3px;
            color: rgba(243, 234, 217, 0.6);
        }
        QLabel#overlayResult { font-size: 20px; font-weight: 600; color: #e8c87a; }
        QLabel#modeTitleLabel, QLabel#onlineTitleLabel {
            font-size: 11px;
            font-weight: 600;
            letter-spacing: 2px;
            color: rgba(243, 234, 217, 0.55);
        }
        QPushButton {
            color: #f3ead9;
            background: rgba(255, 255, 255, 0.08);
            border: 1px solid rgba(255, 255, 255, 0.15);
            border-radius: 8px;
            padding: 7px 12px;
        }
        QPushButton:hover { background: rgba(255, 255, 255, 0.16); }
        QPushButton:pressed { background: rgba(0, 0, 0, 0.25); }
        QPushButton[activeMode="true"] {
            background: rgba(232, 200, 122, 0.22);
            border: 1px solid rgba(232, 200, 122, 0.8);
            color: #e8c87a;
            font-weight: 600;
        }
        QPushButton[activeMode="true"]:hover { background: rgba(232, 200, 122, 0.3); }
        QSlider::groove:horizontal {
            height: 4px;
            background: rgba(255, 255, 255, 0.18);
            border-radius: 2px;
        }
        QSlider::handle:horizontal {
            width: 16px;
            height: 16px;
            margin: -6px 0;
            border-radius: 8px;
            background: #e8c87a;
        }
        QSlider::sub-page:horizontal { background: #b98a4e; border-radius: 2px; }
        QLineEdit {
            color: #f3ead9;
            background: rgba(0, 0, 0, 0.25);
            border: 1px solid rgba(255, 255, 255, 0.15);
            border-radius: 6px;
            padding: 5px 8px;
        }
        QScrollArea { background: transparent; border: none; }
        QScrollArea > QWidget > QWidget { background: transparent; }
        QScrollBar:vertical {
            width: 6px;
            background: transparent;
        }
        QScrollBar::handle:vertical {
            background: rgba(255, 255, 255, 0.25);
            border-radius: 3px;
            min-height: 20px;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    )"));
}

#include "dashboard.h"
#include "matchcard.h"
#include "matchinfo.h"
#include "scorecard.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <QDebug>
#include <QApplication>

Dashboard::Dashboard(QWidget *parent)
    : QWidget(parent),
    m_mainLayout(new QVBoxLayout(this)),
    m_scroll(new QScrollArea),
    m_container(new QWidget),
    m_cardsLayout(new QVBoxLayout),
    m_loadingLabel(new QLabel("Loading matches...")),
    m_networkManager(new QNetworkAccessManager(this)),
    m_refreshTimer(new QTimer(this)),
    m_currentRequestType("live")
{
    setupUi();

    // CONNECT NETWORK REPLY
    connect(m_networkManager, &QNetworkAccessManager::finished,
            this, &Dashboard::onNetworkFinished);

    // AUTO LOAD
    QTimer::singleShot(0, this, [this]() {
        loadMatches("live");
    });

    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        loadMatches(m_currentRequestType);
    });

    m_refreshTimer->start(30000); // 30 sec refresh
}

void Dashboard::setupUi()
{
    // Main background - Cricbuzz light gray
    setStyleSheet("QWidget { background:#F5F5F5; font-family: 'Segoe UI', Arial, sans-serif; }");
    m_mainLayout->setContentsMargins(0,0,0,0);
    m_mainLayout->setSpacing(0);

    // HEADER
    m_mainLayout->addWidget(createHeader());

    // ---------------------- NAVIGATION TABS ----------------------
    QWidget *navWidget = new QWidget();
    navWidget->setStyleSheet("background:white; border-bottom: 2px solid #E8E8E8;");
    QHBoxLayout *nav = new QHBoxLayout(navWidget);
    nav->setContentsMargins(30, 0, 30, 0);
    nav->setSpacing(0);

    m_btnLive = new QPushButton("LIVE");
    m_btnRecent = new QPushButton("RECENT");
    m_btnUpcoming = new QPushButton("UPCOMING");

    const QList<QPushButton*> all = {m_btnLive, m_btnRecent, m_btnUpcoming};
    for (auto *b : all) {
        b->setCheckable(true);
        b->setFixedHeight(50);
        b->setMinimumWidth(120);
        b->setCursor(Qt::PointingHandCursor);
        // Clean material design tabs
        b->setStyleSheet(
            "QPushButton {"
            "   background: transparent;"
            "   color: #555;"
            "   border: none;"
            "   border-bottom: 3px solid transparent;"
            "   font-size: 14px;"
            "   font-weight: 600;"
            "   padding: 0px 20px;"
            "}"
            "QPushButton:hover {"
            "   color: #009270;"
            "   background: #f1f8f6;"
            "}"
            "QPushButton:checked {"
            "   background: transparent;"
            "   color: #009270;"
            "   border-bottom: 3px solid #009270;"
            "}"
        );
        nav->addWidget(b);
    }

    nav->addStretch();
    m_btnLive->setChecked(true);

    connect(m_btnLive, &QPushButton::clicked, this, [this]() {
        m_btnRecent->setChecked(false);
        m_btnUpcoming->setChecked(false);
        loadMatches("live");
    });
    connect(m_btnRecent, &QPushButton::clicked, this, [this]() {
        m_btnLive->setChecked(false);
        m_btnUpcoming->setChecked(false);
        loadMatches("recent");
    });
    connect(m_btnUpcoming, &QPushButton::clicked, this, [this]() {
        m_btnLive->setChecked(false);
        m_btnRecent->setChecked(false);
        loadMatches("upcoming");
    });

    m_mainLayout->addWidget(navWidget);

    // ------------------ LOADING LABEL ------------------
    m_loadingLabel->setStyleSheet(
        "color: #6C757D;"
        "font-size: 16px;"
        "font-weight: 500;"
        "padding: 40px;"
        "background: white;"
    );
    m_loadingLabel->setAlignment(Qt::AlignCenter);

    // ------------------ SCROLL AREA (MATCH CARDS) ------------------
    m_scroll->setStyleSheet(
        "QScrollArea {"
        "   border: none;"
        "   background: #F5F5F5;"
        "}"
        "QScrollBar:vertical {"
        "   background: #F5F5F5;"
        "   width: 10px;"
        "   border-radius: 5px;"
        "   margin: 2px;"
        "}"
        "QScrollBar::handle:vertical {"
        "   background: #C8C8C8;"
        "   border-radius: 5px;"
        "   min-height: 30px;"
        "}"
        "QScrollBar::handle:vertical:hover {"
        "   background: #09B83E;"
        "}"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {"
        "   background: none;"
        "   border: none;"
        "}"
    );

    m_container->setStyleSheet("background: transparent;");
    m_container->setLayout(m_cardsLayout);
    m_cardsLayout->setAlignment(Qt::AlignTop);
    m_cardsLayout->setSpacing(12);
    m_cardsLayout->setContentsMargins(30, 20, 30, 20);

    m_scroll->setWidgetResizable(true);
    m_scroll->setWidget(m_container);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_mainLayout->addWidget(m_loadingLabel);
    m_mainLayout->addWidget(m_scroll, 1);

    // API KEYS
    m_apiHost = "cricbuzz-cricket.p.rapidapi.com";
    m_apiKey  = "a3704a727cmshbfb37f29a117ed5p15d7d3jsn34a6d602b3e3";
}

QWidget* Dashboard::createHeader()
{
    auto *h = new QWidget;
    h->setFixedHeight(65);
    // Cricbuzz Core Green: #009270
    h->setStyleSheet(
        "background-color: #009270;"
        "border-bottom: 4px solid #007A5E;"
    );

    auto *l = new QHBoxLayout(h);
    l->setContentsMargins(30, 0, 30, 0);
    l->setSpacing(15);

    // Logo emoji
    QLabel *logo = new QLabel("🏏");
    logo->setStyleSheet("font-size: 28px; background: transparent;");

    // Title
    QLabel *title = new QLabel("Cricbuzz");
    title->setStyleSheet(
        "color: white;"
        "font-size: 24px;"
        "font-weight: 900;"
        "background: transparent;"
        "font-family: 'Segoe UI', sans-serif;"
    );

    QLabel *subtitle = new QLabel("Live Scores");
    subtitle->setStyleSheet(
        "color: rgba(255, 255, 255, 0.9);"
        "font-size: 13px;"
        "font-weight: 500;"
        "background: transparent;"
        "margin-left: 8px;"
        "padding-top: 6px;"
    );

    l->addWidget(logo);
    l->addWidget(title);
    l->addWidget(subtitle);
    l->addStretch();

    // REFRESH BUTTON
    QPushButton *refresh = new QPushButton("⟳ Refresh");
    refresh->setFixedHeight(36);
    refresh->setCursor(Qt::PointingHandCursor);
    refresh->setStyleSheet(
        "QPushButton {"
        "   background: rgba(255, 255, 255, 0.2);"
        "   color: white;"
        "   border: none;"
        "   border-radius: 18px;"
        "   padding: 8px 20px;"
        "   font-size: 13px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: rgba(255, 255, 255, 0.3);"
        "}"
        "QPushButton:pressed {"
        "   background: rgba(255, 255, 255, 0.1);"
        "}"
    );
    connect(refresh, &QPushButton::clicked, this, [this]() {
        loadMatches(m_currentRequestType);
    });

    l->addWidget(refresh);

    return h;
}

void Dashboard::loadMatches(const QString &type)
{
    m_currentRequestType = type;

    m_loadingLabel->setVisible(true);
    m_loadingLabel->setText("Loading...");

    clearCards();

    QString url;

    // Use local Python backend
    if (type == "live")
        url = "http://127.0.0.1:8000/matches?type=live";
    else if (type == "recent")
        url = "http://127.0.0.1:8000/matches?type=recent";
    else
        url = "http://127.0.0.1:8000/matches?type=upcoming";

    fetchMatchData(url);
}

void Dashboard::fetchMatchData(const QString &url)
{
    QNetworkRequest req((QUrl(url)));
    // Local backend doesn't need API keys
    req.setHeader(QNetworkRequest::UserAgentHeader, "CricbuzzQt/1.0");

    m_networkManager->get(req);
}

void Dashboard::onNetworkFinished(QNetworkReply *reply)
{
    if (!reply) return;

    if (reply->error() != QNetworkReply::NoError) {
        QString err = reply->errorString();
        qDebug() << "Network Error:" << err;
        m_loadingLabel->setText("Network error: " + err + "\n\nCheck API Key or Internet.");
        reply->deleteLater();
        return;
    }

    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);

    bool hasMatch = false;

    if (doc.isObject())
        hasMatch = parseAndAddMatches(doc.object());

    finishLoading(hasMatch);

    reply->deleteLater();
}

bool Dashboard::parseAndAddMatches(const QJsonObject &root)
{
    bool found = false;

    const QJsonArray typeMatches = root.value("typeMatches").toArray();

    for (const QJsonValue &tmVal : typeMatches)
    {
        QJsonObject tmObj = tmVal.toObject();
        const QJsonArray seriesMatches = tmObj.value("seriesMatches").toArray();

        for (const QJsonValue &serVal : seriesMatches)
        {
            QJsonObject wrapperObj = serVal.toObject().value("seriesAdWrapper").toObject();
            const QJsonArray matches = wrapperObj.value("matches").toArray();

            for (const QJsonValue &matchVal : matches)
            {
                QJsonObject match = matchVal.toObject();
                QJsonObject info = match.value("matchInfo").toObject();
                QJsonObject score = match.value("matchScore").toObject();

                if (info.isEmpty()) continue;

                MatchInfo mi;
                mi.id     = QString::number(info.value("matchId").toInt());
                mi.title  = info.value("seriesName").toString();
                mi.team1  = info.value("team1").toObject().value("teamName").toString();
                mi.team2  = info.value("team2").toObject().value("teamName").toString();
                mi.status = info.value("status").toString();

                // team1 score
                if (score.contains("team1Score")) {
                    QJsonObject inn = score["team1Score"].toObject().value("inngs1").toObject();
                    mi.team1Score = QString("%1/%2 (%3 ov)")
                                        .arg(inn["runs"].toInt())
                                        .arg(inn["wickets"].toInt())
                                        .arg(inn["overs"].toDouble());
                }

                // team2 score
                if (score.contains("team2Score")) {
                    QJsonObject inn = score["team2Score"].toObject().value("inngs1").toObject();
                    mi.team2Score = QString("%1/%2 (%3 ov)")
                                        .arg(inn["runs"].toInt())
                                        .arg(inn["wickets"].toInt())
                                        .arg(inn["overs"].toDouble());
                }

                addMatchCard(mi);
                found = true;
            }
        }
    }

    return found;
}

void Dashboard::addMatchCard(const MatchInfo &info)
{
    auto *card = new MatchCard(info, m_container);
    m_cards.append(card);
    m_cardsLayout->addWidget(card);    // Connect click signal
    connect(card, &MatchCard::scorecardClicked, this, &Dashboard::onScorecardRequested);

    m_cards.push_back(card);
    m_cardsLayout->addWidget(card);
}

void Dashboard::onScorecardRequested(const QString &matchId, const QString &matchName)
{
    qDebug() << "Scorecard requested for:" << matchId << "Name:" << matchName;
    
    // Determine if match is live (based on current tab or cached status)
    bool isLive = (m_currentRequestType == "live");
    
    Scorecard *sc = new Scorecard(matchId, matchName, m_apiHost, m_apiKey, isLive, this);
    sc->setAttribute(Qt::WA_DeleteOnClose);
    sc->exec();
}

void Dashboard::finishLoading(bool hasMatch)
{
    if (!hasMatch)
        m_loadingLabel->setText("No matches available.");
    else
        m_loadingLabel->setVisible(false);

    m_cardsLayout->addStretch();
}

void Dashboard::clearCards()
{
    for (auto *c : m_cards)
        delete c;

    m_cards.clear();

    while (QLayoutItem *it = m_cardsLayout->takeAt(0)) {
        if (it->widget()) delete it->widget();
        delete it;
    }
}

Dashboard::~Dashboard() {}

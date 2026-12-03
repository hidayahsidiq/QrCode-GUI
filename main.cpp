// main.cpp
// QR Code Generator GUI — Qt 6 rewrite (originally gtkmm-4.0)
//
// Build with CMake (recommended):
//   cmake -B build && cmake --build build
//
// Or manually with Qt6:
//   g++ -std=c++17 -fPIC main.cpp QrCode.cpp \
//       $(pkg-config --cflags --libs Qt6Widgets Qt6Gui Qt6Core) -o qr_gui_qt
//   (Qt's moc must process this file; CMake handles that automatically via AUTOMOC)

#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QColorDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QImage>
#ifdef HAVE_QT_SVG
#include <QSvgRenderer>
#endif
#include <QStackedWidget>
#include <QGroupBox>

#include <cmath>
#include <exception>
#include <string>

#include "QrCode.hpp" // Nayuki QrCode library (unchanged, pure C++)

using qrcodegen::QrCode;

#ifndef M_PI
constexpr double M_PI = 3.14159265358979323846;
#endif

// ---------------------------------------------------------------------------
// QR drawing area — replaces Gtk::DrawingArea + Cairo drawing with QWidget +
// QPainter. The rendering logic (frame, border, module shapes, logo, label
// bar) is a direct port of the gtkmm version.
// ---------------------------------------------------------------------------
class QrCanvas : public QWidget {
    Q_OBJECT
public:
    explicit QrCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(300, 300);
    }

    void setCode(const QrCode &code) {
        m_qr = code;
        update(); // queue repaint, like queue_draw() in gtkmm
    }

    void setColor(const QColor &c) { m_color = c; update(); }
    void setShape(const QString &s) { m_shape = s; update(); }
    void setLogo(const QPixmap &pixmap) { m_logo = pixmap; update(); }
    void setLogoEnabled(bool on) { m_logoEnabled = on; update(); }
    void setLogoPercent(int pct) { m_logoPercent = pct; update(); }

    // Render the current QR into an image at fixed scale (used for PNG export)
    QImage renderToImage(int modulePixel = 10, int frameThickness = 20,
                         int labelHeight = 60) const {
        const int modules = m_qr.getSize();
        if (modules <= 0) return QImage();

        const int borderModules = 4;
        const int qrPixelSize = (modules + 2 * borderModules) * modulePixel;
        const int outWidth = qrPixelSize + 2 * frameThickness;
        const int outHeight = outWidth + labelHeight;

        QImage img(outWidth, outHeight, QImage::Format_ARGB32);
        img.fill(Qt::white);

        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, false);
        drawContent(p, outWidth, outHeight, frameThickness, labelHeight,
                    static_cast<double>(modulePixel));
        p.end();
        return img;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.fillRect(rect(), Qt::white);

        const int width = this->width();
        const int height = this->height();
        if (m_qr.getSize() <= 0 || width <= 0 || height <= 0) return;

        // Keep the QR square and centered, same layout math as the gtkmm code
        const double frameThickness =
            std::max(8.0, std::min(width, height) * 0.03);
        const double labelHeight =
            std::max(28.0, std::min(width, height) * 0.08);

        double side = std::min(width, height) - 2.0 * frameThickness - labelHeight;
        if (side <= 0) side = std::min(width, height) - 2.0 * frameThickness;

        const int modules = m_qr.getSize();
        const int borderModules = 4;
        double pixelsPerModule = std::floor(side / (modules + 2.0 * borderModules));
        if (pixelsPerModule < 1.0) pixelsPerModule = 1.0;

        const double qrPixelSize = (modules + 2.0 * borderModules) * pixelsPerModule;
        const double outWidth = qrPixelSize + 2.0 * frameThickness;
        const double outHeight = outWidth + labelHeight;
        const double offsetX = (width - outWidth) / 2.0;
        const double offsetY = (height - outHeight) / 2.0;

        p.save();
        p.translate(offsetX, offsetY);
        drawContent(p, outWidth, outHeight, frameThickness, labelHeight,
                    pixelsPerModule);
        p.restore();
    }

private:
    // Shared drawing routine for both preview and export. Origin (0,0) is the
    // top-left of the whole output (frame + label bar).
    void drawContent(QPainter &p, double outWidth, double outHeight,
                     double frameThickness, double labelHeight,
                     double pixelsPerModule) const {
        Q_UNUSED(outHeight);
        const int modules = m_qr.getSize();
        const int borderModules = 4;
        const double qrPixelSize = (modules + 2.0 * borderModules) * pixelsPerModule;

        // black frame
        p.fillRect(QRectF(0, 0, outWidth, outWidth), Qt::black);

        // inner white area
        const double innerX = frameThickness;
        const double innerY = frameThickness;
        p.fillRect(QRectF(innerX, innerY, qrPixelSize, qrPixelSize), Qt::white);

        // modules
        p.setPen(Qt::NoPen);
        p.setBrush(m_color);
        const double startX = innerX + borderModules * pixelsPerModule;
        const double startY = innerY + borderModules * pixelsPerModule;

        for (int y = 0; y < modules; ++y) {
            for (int x = 0; x < modules; ++x) {
                if (!m_qr.getModule(x, y)) continue;
                const double rx = startX + x * pixelsPerModule;
                const double ry = startY + y * pixelsPerModule;
                QRectF r(rx, ry, pixelsPerModule, pixelsPerModule);

                if (m_shape == "Circle") {
                    p.drawEllipse(r);
                } else if (m_shape == "Rounded") {
                    const double rad = std::max(1.0, pixelsPerModule * 0.25);
                    p.drawRoundedRect(r, rad, rad);
                } else { // Square
                    p.drawRect(r);
                }
            }
        }

        // logo (proportional scaling with white padding)
        if (m_logoEnabled && !m_logo.isNull()) {
            const double pct = m_logoPercent / 100.0;
            const double logoMax = qrPixelSize * pct;
            const int origW = m_logo.width();
            const int origH = m_logo.height();
            if (origW > 0 && origH > 0) {
                const double scaleLogo = std::min(logoMax / origW, logoMax / origH);
                const int newW = std::max(1, static_cast<int>(origW * scaleLogo + 0.5));
                const int newH = std::max(1, static_cast<int>(origH * scaleLogo + 0.5));
                const double lx = innerX + (qrPixelSize - newW) / 2.0;
                const double ly = innerY + (qrPixelSize - newH) / 2.0;

                const double pad = std::max(2.0, std::min(newW, newH) * 0.06);
                p.fillRect(QRectF(lx - pad, ly - pad, newW + 2 * pad, newH + 2 * pad),
                           Qt::white);

                p.setRenderHint(QPainter::SmoothPixmapTransform, true);
                p.drawPixmap(QRectF(lx, ly, newW, newH), m_logo,
                             QRectF(0, 0, origW, origH));
                p.setRenderHint(QPainter::SmoothPixmapTransform, false);
            }
        }

        // bottom label bar with centered "SCAN ME"
        const double labelY = outWidth;
        p.fillRect(QRectF(0, labelY, outWidth, labelHeight), Qt::black);

        QFont f = p.font();
        f.setFamily("Sans");
        f.setBold(true);
        f.setPointSizeF(std::max(12.0, labelHeight * 0.45 * 0.75)); // px->pt approx
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QRectF(0, labelY, outWidth, labelHeight),
                   Qt::AlignCenter, "SCAN ME");
    }

    QrCode m_qr = QrCode::encodeText(" ", QrCode::Ecc::LOW);
    QColor m_color = Qt::black;
    QString m_shape = "Square";
    QPixmap m_logo;
    bool m_logoEnabled = false;
    int m_logoPercent = 25;
};

// ---------------------------------------------------------------------------
// Main window — direct port of the gtkmm QRWindow class.
// ---------------------------------------------------------------------------
class QRWindow : public QMainWindow {
    Q_OBJECT
public:
    QRWindow() {
        setWindowTitle("QR Code Generator - Qt 6");
        resize(700, 920);

        auto *central = new QWidget(this);
        auto *layout = new QVBoxLayout(central);
        layout->setContentsMargins(10, 10, 10, 10);
        layout->setSpacing(8);
        setCentralWidget(central);

        // Mode selector
        m_modeCombo = new QComboBox(central);
        m_modeCombo->addItems({"Text / URL", "Wi-Fi", "vCard", "Image URL", "Location"});
        connect(m_modeCombo, &QComboBox::currentTextChanged,
                this, &QRWindow::onModeChanged);
        layout->addWidget(m_modeCombo);

        // Stacked input pages (replaces show/hide of Gtk::Box widgets)
        m_stack = new QStackedWidget(central);
        layout->addWidget(m_stack);

        // Page 0: generic text entry (live)
        m_entry = new QLineEdit;
        m_entry->setPlaceholderText("Enter text or URL...");
        connect(m_entry, &QLineEdit::textChanged, this, &QRWindow::updateQr);
        m_stack->addWidget(m_entry);

        // Page 1: Wi-Fi inputs (live)
        auto *wifiBox = new QWidget;
        auto *wifiLay = new QVBoxLayout(wifiBox);
        wifiLay->setContentsMargins(0, 0, 0, 0);
        m_wifiSsid = new QLineEdit;
        m_wifiSsid->setPlaceholderText("SSID (network name)");
        m_wifiPass = new QLineEdit;
        m_wifiPass->setPlaceholderText("Password");
        m_wifiPass->setEchoMode(QLineEdit::Password);
        m_wifiEnc = new QComboBox;
        m_wifiEnc->addItems({"WPA/WPA2", "WEP", "None"});
        for (QLineEdit *e : {m_wifiSsid, m_wifiPass})
            connect(e, &QLineEdit::textChanged, this, &QRWindow::updateQr);
        connect(m_wifiEnc, &QComboBox::currentTextChanged, this, &QRWindow::updateQr);
        wifiLay->addWidget(m_wifiSsid);
        wifiLay->addWidget(m_wifiPass);
        wifiLay->addWidget(m_wifiEnc);
        m_stack->addWidget(wifiBox);

        // Page 2: vCard inputs (live)
        auto *vcardBox = new QWidget;
        auto *vcardLay = new QVBoxLayout(vcardBox);
        vcardLay->setContentsMargins(0, 0, 0, 0);
        m_vcardName = new QLineEdit;
        m_vcardName->setPlaceholderText("Full name (FN)");
        m_vcardTel = new QLineEdit;
        m_vcardTel->setPlaceholderText("Phone");
        m_vcardEmail = new QLineEdit;
        m_vcardEmail->setPlaceholderText("Email");
        for (QLineEdit *e : {m_vcardName, m_vcardTel, m_vcardEmail})
            connect(e, &QLineEdit::textChanged, this, &QRWindow::updateQr);
        vcardLay->addWidget(m_vcardName);
        vcardLay->addWidget(m_vcardTel);
        vcardLay->addWidget(m_vcardEmail);
        m_stack->addWidget(vcardBox);

        // Page 3: Location inputs (live)
        auto *locBox = new QWidget;
        auto *locLay = new QVBoxLayout(locBox);
        locLay->setContentsMargins(0, 0, 0, 0);
        m_locLat = new QLineEdit;
        m_locLat->setPlaceholderText("Latitude (e.g. -6.200000)");
        m_locLon = new QLineEdit;
        m_locLon->setPlaceholderText("Longitude (e.g. 106.816666)");
        for (QLineEdit *e : {m_locLat, m_locLon})
            connect(e, &QLineEdit::textChanged, this, &QRWindow::updateQr);
        locLay->addWidget(m_locLat);
        locLay->addWidget(m_locLon);
        m_stack->addWidget(locBox);

        // Note: "Image URL" reuses page 0 (the generic entry), same as gtkmm version

        // Color & shape (live)
        auto *colorRow = new QHBoxLayout;
        colorRow->addWidget(new QLabel("Module Color:", central));
        m_colorButton = new QPushButton(central);
        m_colorButton->setFixedSize(60, 24);
        updateColorButton();
        connect(m_colorButton, &QPushButton::clicked, this, &QRWindow::onPickColor);
        colorRow->addWidget(m_colorButton);
        colorRow->addStretch();
        layout->addLayout(colorRow);

        auto *shapeRow = new QHBoxLayout;
        shapeRow->addWidget(new QLabel("Module Shape:", central));
        m_shapeCombo = new QComboBox(central);
        m_shapeCombo->addItems({"Square", "Circle", "Rounded"});
        connect(m_shapeCombo, &QComboBox::currentTextChanged,
                this, &QRWindow::updateQr);
        shapeRow->addWidget(m_shapeCombo);
        shapeRow->addStretch();
        layout->addLayout(shapeRow);

        // Logo controls
        auto *logoRow = new QHBoxLayout;
        m_logoButton = new QPushButton("Select Logo...", central);
        connect(m_logoButton, &QPushButton::clicked, this, &QRWindow::onSelectLogo);
        logoRow->addWidget(m_logoButton);
        m_logoEnable = new QCheckBox("Enable Logo", central);
        connect(m_logoEnable, &QCheckBox::toggled, this, [this](bool on) {
            m_canvas->setLogoEnabled(on);
        });
        logoRow->addWidget(m_logoEnable);
        logoRow->addStretch();
        layout->addLayout(logoRow);

        auto *logoSizeRow = new QHBoxLayout;
        logoSizeRow->addWidget(new QLabel("Logo size (%):", central));
        m_logoSizeSpin = new QSpinBox(central);
        m_logoSizeSpin->setRange(5, 60);
        m_logoSizeSpin->setValue(25);
        connect(m_logoSizeSpin, qOverload<int>(&QSpinBox::valueChanged),
                this, [this](int v) { m_canvas->setLogoPercent(v); });
        logoSizeRow->addWidget(m_logoSizeSpin);
        logoSizeRow->addStretch();
        layout->addLayout(logoSizeRow);

        // Save button
        m_saveButton = new QPushButton("Save as PNG", central);
        connect(m_saveButton, &QPushButton::clicked, this, &QRWindow::onSavePng);
        layout->addWidget(m_saveButton);

        // Drawing area (expands to fill remaining space)
        m_canvas = new QrCanvas(central);
        layout->addWidget(m_canvas, 1);

        // defaults
        m_lastContent = QStringLiteral("https://raymii.org");
        m_entry->setText(m_lastContent);
        try {
            QrCode qr = QrCode::encodeText(m_lastContent.toUtf8().constData(),
                                           QrCode::Ecc::MEDIUM);
            m_canvas->setCode(qr);
        } catch (const std::exception &) { /* ignore at startup */ }
    }

private slots:
    // Build content string from current inputs (port of build_content_from_inputs)
    QString buildContentFromInputs() const {
        const QString mode = m_modeCombo->currentText();
        if (mode == "Text / URL" || mode == "Image URL") {
            return m_entry->text();
        } else if (mode == "Wi-Fi") {
            const QString ssid = m_wifiSsid->text();
            if (ssid.isEmpty()) return QString();
            const QString pass = m_wifiPass->text();
            const QString enc = m_wifiEnc->currentText();
            QString ss;
            if (enc == "None")
                ss = "WIFI:T:nopass;S:" + escapeSemicolons(ssid) + ";;";
            else
                ss = "WIFI:T:" + enc + ";S:" + escapeSemicolons(ssid) +
                     ";P:" + escapeSemicolons(pass) + ";;";
            return ss;
        } else if (mode == "vCard") {
            const QString name = m_vcardName->text();
            if (name.isEmpty()) return QString();
            QString ss = "BEGIN:VCARD\nVERSION:3.0\nFN:" + escapeVcard(name) + "\n";
            if (!m_vcardTel->text().isEmpty())
                ss += "TEL:" + escapeVcard(m_vcardTel->text()) + "\n";
            if (!m_vcardEmail->text().isEmpty())
                ss += "EMAIL:" + escapeVcard(m_vcardEmail->text()) + "\n";
            ss += "END:VCARD";
            return ss;
        } else if (mode == "Location") {
            const QString lat = m_locLat->text();
            const QString lon = m_locLon->text();
            if (lat.isEmpty() || lon.isEmpty()) return QString();
            return "https://www.google.com/maps?q=" + lat + "," + lon;
        }
        return QString();
    }

    // Live preview update (port of update_qr)
    void updateQr() {
        try {
            const QString content = buildContentFromInputs();
            if (content.isEmpty()) {
                // keep previous QR if inputs are incomplete
                return;
            }
            m_lastContent = content;
            QrCode qr = QrCode::encodeText(content.toUtf8().constData(),
                                           QrCode::Ecc::MEDIUM);
            m_canvas->setCode(qr);
        } catch (const std::exception &ex) {
            qWarning("QR encode error: %s", ex.what());
        }
    }

    void onModeChanged(const QString &mode) {
        if (mode == "Text / URL" || mode == "Image URL")
            m_stack->setCurrentIndex(0);
        else if (mode == "Wi-Fi")
            m_stack->setCurrentIndex(1);
        else if (mode == "vCard")
            m_stack->setCurrentIndex(2);
        else if (mode == "Location")
            m_stack->setCurrentIndex(3);
        updateQr();
    }

    void onPickColor() {
        QColor c = QColorDialog::getColor(m_color, this, "Select module color");
        if (c.isValid()) {
            m_color = c;
            updateColorButton();
            m_canvas->setColor(m_color);
        }
    }

    // Port of on_select_logo (Gtk::FileChooserDialog -> QFileDialog)
    void onSelectLogo() {
        const QString file = QFileDialog::getOpenFileName(
            this, "Select Logo", QString(),
            "Images (*.png *.jpg *.jpeg *.webp *.svg)");
        if (file.isEmpty()) return;

        QPixmap pix;
#ifdef HAVE_QT_SVG
        if (file.endsWith(".svg", Qt::CaseInsensitive)) {
            // Render SVG to pixmap via QtSvg if available
            QSvgRenderer renderer(file);
            if (renderer.isValid()) {
                pix = QPixmap(256, 256);
                pix.fill(Qt::transparent);
                QPainter pp(&pix);
                renderer.render(&pp);
                pp.end();
            }
        } else
#endif
        {
            pix.load(file);
        }

        if (pix.isNull()) {
            showError("Failed to load image: " + file);
            return;
        }
        m_canvas->setLogo(pix);
        m_logoEnable->setChecked(true); // also enables via toggled signal
        showInfo("Logo selected", file);
    }

    // Port of on_save_png — uses QImage/QPainter instead of Cairo surface
    void onSavePng() {
        QImage img = m_canvas->renderToImage();
        if (img.isNull()) {
            showError("No QR to save.");
            return;
        }

        QString path = QFileDialog::getSaveFileName(
            this, "Save QR Code as PNG", "qrcode.png", "PNG images (*.png)");
        if (path.isEmpty()) return;
        if (!path.endsWith(".png", Qt::CaseInsensitive)) path += ".png";

        if (!img.save(path, "PNG")) {
            showError("Failed to save PNG: " + path);
            return;
        }
        showInfo("Saved", "QR image saved successfully.");
    }

private:
    static QString escapeSemicolons(const QString &s) {
        QString out;
        out.reserve(s.size() * 2);
        for (const QChar ch : s) {
            if (ch == '\\' || ch == ';' || ch == ',') {
                out += '\\';
                out += ch;
            } else {
                out += ch;
            }
        }
        return out;
    }

    static QString escapeVcard(const QString &s) {
        QString out;
        out.reserve(s.size());
        for (const QChar ch : s) {
            if (ch == '\n') out += "\\n";
            else out += ch;
        }
        return out;
    }

    void updateColorButton() {
        m_colorButton->setStyleSheet(
            QStringLiteral("background-color: %1; border: 1px solid #888;")
                .arg(m_color.name()));
    }

    void showError(const QString &msg) {
        QMessageBox::critical(this, "Error", msg);
    }
    void showInfo(const QString &title, const QString &msg) {
        QMessageBox::information(this, title, msg);
    }

    // UI widgets
    QComboBox     *m_modeCombo   = nullptr;
    QStackedWidget *m_stack      = nullptr;
    QLineEdit     *m_entry       = nullptr;
    QLineEdit     *m_wifiSsid    = nullptr;
    QLineEdit     *m_wifiPass    = nullptr;
    QComboBox     *m_wifiEnc     = nullptr;
    QLineEdit     *m_vcardName   = nullptr;
    QLineEdit     *m_vcardTel    = nullptr;
    QLineEdit     *m_vcardEmail  = nullptr;
    QLineEdit     *m_locLat      = nullptr;
    QLineEdit     *m_locLon      = nullptr;
    QPushButton   *m_colorButton = nullptr;
    QComboBox     *m_shapeCombo  = nullptr;
    QPushButton   *m_logoButton  = nullptr;
    QCheckBox     *m_logoEnable  = nullptr;
    QSpinBox      *m_logoSizeSpin = nullptr;
    QPushButton   *m_saveButton  = nullptr;
    QrCanvas      *m_canvas      = nullptr;

    // State
    QColor m_color = Qt::black;
    QString m_lastContent;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("qrgui-qt");

    QRWindow w;
    w.show();
    return app.exec();
}

#include "main.moc" // required because Q_OBJECT classes live in this .cpp (AUTOMOC handles it via CMake)

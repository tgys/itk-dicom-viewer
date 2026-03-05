#include <QApplication>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeView>
#include <QFileSystemModel>
#include <QDir>
#include <QLabel>
#include <QPalette>
#include <QColor>
#include <QFileInfo>
#include <QTimer>
#include <QMessageBox>
#include <QtConcurrent>
#include <QFutureWatcher>

#include <iostream>
#include <cstring>
#include <algorithm>

// ITK
#include <itkImage.h>
#include <itkImageSeriesReader.h>
#include <itkGDCMImageIO.h>
#include <itkGDCMSeriesFileNames.h>

// VTK
#include <vtkSmartPointer.h>
#include <vtkImageData.h>
#include <vtkRenderer.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkVolume.h>
#include <vtkVolumeProperty.h>
#include <vtkColorTransferFunction.h>
#include <vtkPiecewiseFunction.h>
#include <vtkGPUVolumeRayCastMapper.h>
#include <vtkCamera.h>
#include <vtkLight.h>
#include <vtkSliderRepresentation2D.h>
#include <vtkSliderWidget.h>
#include <vtkTextProperty.h>
#include <vtkProperty2D.h>
#include <vtkCallbackCommand.h>
#include <vtkTextActor.h>
#include <vtkButtonWidget.h>
#include <vtkTexturedButtonRepresentation2D.h>
#include <vtkImageData.h>
#include <vtkMarchingCubes.h>
#include <vtkSTLWriter.h>
#include <vtkWindowToImageFilter.h>
#include <QFileDialog>

struct Pipeline {
    vtkSmartPointer<vtkImageData> imageData;
    vtkSmartPointer<vtkGPUVolumeRayCastMapper> volumeMapper;
    vtkSmartPointer<vtkVolumeProperty> volumeProperty;
    vtkSmartPointer<vtkColorTransferFunction> colorFunc;
    vtkSmartPointer<vtkPiecewiseFunction> opacityFunc;
    vtkSmartPointer<vtkVolume> volume;
    vtkSmartPointer<vtkRenderWindow> window;
    vtkSmartPointer<vtkRenderer> renderer;
    vtkSmartPointer<vtkRenderWindowInteractor> interactor;
    vtkSmartPointer<vtkTextActor> loadingActor;
    double scalarRange[2];

    // Slider values
    double windowCenter = 300;
    double windowWidth = 1500;
    double fleshOpacity = 0.0;
    double specular = 0.107;
    double ambient = 0.15;
    double diffuse = 0.680;
};

static Pipeline* g_pipeline = nullptr;

static void updateTransferFunctions() {
    if (!g_pipeline) return;

    double low = g_pipeline->windowCenter - g_pipeline->windowWidth / 2.0;
    double high = g_pipeline->windowCenter + g_pipeline->windowWidth / 2.0;

    double boneThreshold = 800;
    double teethStart = 1300;
    double teethPeak = 2000;
    double boneOpacityStart = 800;

    g_pipeline->opacityFunc->RemoveAllPoints();
    g_pipeline->opacityFunc->AddPoint(low - 100, 0.0);
    g_pipeline->opacityFunc->AddPoint(low, 0.0);

    if (g_pipeline->fleshOpacity < 0.01) {
        g_pipeline->opacityFunc->AddPoint(boneOpacityStart - 1, 0.0);
        g_pipeline->opacityFunc->AddPoint(boneOpacityStart, 0.5);
    } else {
        g_pipeline->opacityFunc->AddPoint(low + g_pipeline->windowWidth * 0.1, g_pipeline->fleshOpacity);
        g_pipeline->opacityFunc->AddPoint(g_pipeline->windowCenter, g_pipeline->fleshOpacity);
        g_pipeline->opacityFunc->AddPoint(boneOpacityStart - 100, g_pipeline->fleshOpacity);
        g_pipeline->opacityFunc->AddPoint(boneOpacityStart, std::max(0.5, g_pipeline->fleshOpacity));
    }

    g_pipeline->opacityFunc->AddPoint(boneOpacityStart + 200, 0.7);
    g_pipeline->opacityFunc->AddPoint(teethStart, 0.85);
    g_pipeline->opacityFunc->AddPoint(teethPeak, 1.0);
    g_pipeline->opacityFunc->AddPoint(high + 1000, 1.0);

    g_pipeline->colorFunc->RemoveAllPoints();
    g_pipeline->colorFunc->AddRGBPoint(low - 100, 0.0, 0.0, 0.0);
    g_pipeline->colorFunc->AddRGBPoint(low, 0.15, 0.05, 0.05);
    g_pipeline->colorFunc->AddRGBPoint(low + g_pipeline->windowWidth * 0.15, 0.6, 0.35, 0.3);
    g_pipeline->colorFunc->AddRGBPoint(low + g_pipeline->windowWidth * 0.3, 0.8, 0.55, 0.45);
    g_pipeline->colorFunc->AddRGBPoint(g_pipeline->windowCenter, 0.75, 0.55, 0.45);
    g_pipeline->colorFunc->AddRGBPoint(boneThreshold, 0.42, 0.35, 0.28);
    g_pipeline->colorFunc->AddRGBPoint(boneThreshold + 250, 0.5, 0.42, 0.35);
    g_pipeline->colorFunc->AddRGBPoint(teethStart, 0.88, 0.85, 0.82);
    g_pipeline->colorFunc->AddRGBPoint(teethStart + 200, 0.96, 0.95, 0.93);
    g_pipeline->colorFunc->AddRGBPoint(teethPeak, 1.0, 1.0, 1.0);
    g_pipeline->colorFunc->AddRGBPoint(high + 1000, 1.0, 1.0, 1.0);

    g_pipeline->volumeProperty->SetAmbient(g_pipeline->ambient);
    g_pipeline->volumeProperty->SetDiffuse(g_pipeline->diffuse);
    g_pipeline->volumeProperty->SetSpecular(g_pipeline->specular);
    g_pipeline->volumeProperty->SetSpecularPower(50);
    g_pipeline->volumeProperty->Modified();

    g_pipeline->window->Render();
}

// Slider callback
class SliderCallback : public vtkCallbackCommand {
public:
    enum SliderType { WindowCenter, WindowWidth, Flesh, Specular, Ambient, Diffuse };
    SliderType type;

    static SliderCallback* New() { return new SliderCallback; }

    void Execute(vtkObject* caller, unsigned long, void*) override {
        vtkSliderWidget* slider = reinterpret_cast<vtkSliderWidget*>(caller);
        double val = static_cast<vtkSliderRepresentation2D*>(slider->GetRepresentation())->GetValue();

        switch (type) {
            case WindowCenter: g_pipeline->windowCenter = val; break;
            case WindowWidth: g_pipeline->windowWidth = val; break;
            case Flesh: g_pipeline->fleshOpacity = val; break;
            case Specular: g_pipeline->specular = val; break;
            case Ambient: g_pipeline->ambient = val; break;
            case Diffuse: g_pipeline->diffuse = val; break;
        }
        updateTransferFunctions();
    }
};

// Global state for export spinner animation
static int g_spinnerTimerId = -1;
static int g_spinnerFrame = 0;
static bool g_exportInProgress = false;

class SpinnerTimerCallback : public vtkCallbackCommand {
public:
    static SpinnerTimerCallback* New() { return new SpinnerTimerCallback; }

    void Execute(vtkObject* caller, unsigned long eventId, void*) override {
        if (eventId != vtkCommand::TimerEvent) return;
        if (!g_pipeline || !g_exportInProgress) return;

        static const char* spinnerFrames[] = {
            "Exporting  |", "Exporting  /", "Exporting  -", "Exporting  \\"
        };

        g_spinnerFrame = (g_spinnerFrame + 1) % 4;
        g_pipeline->loadingActor->SetInput(spinnerFrames[g_spinnerFrame]);
        g_pipeline->window->Render();

        // Process Qt events so QFutureWatcher signals can be delivered
        QApplication::processEvents();
    }
};

class ExportSTLCallback : public vtkCallbackCommand {
public:
    static ExportSTLCallback* New() { return new ExportSTLCallback; }

    void Execute(vtkObject* caller, unsigned long eventId, void*) override {
        if (eventId != vtkCommand::StateChangedEvent) return;

        vtkButtonWidget* button = reinterpret_cast<vtkButtonWidget*>(caller);
        auto* rep = static_cast<vtkTexturedButtonRepresentation2D*>(button->GetRepresentation());
        if (rep->GetState() == 0) return;

        if (!g_pipeline || !g_pipeline->imageData) return;
        if (g_exportInProgress) return;  // Prevent multiple exports

        QString saveDir = QFileDialog::getExistingDirectory(
            nullptr, "Select folder to save STL", QDir::homePath());

        if (saveDir.isEmpty()) return;

        QString filePath = saveDir + "/dicom_export.stl";

        std::cerr << "[INFO] Exporting STL to: " << filePath.toStdString() << "\n";

        // Show loading indicator overlay
        g_exportInProgress = true;
        g_pipeline->loadingActor->SetInput("Exporting  |");
        g_pipeline->loadingActor->SetVisibility(true);
        g_pipeline->window->Render();

        // Start VTK timer for spinner animation (100ms interval)
        g_spinnerTimerId = g_pipeline->interactor->CreateRepeatingTimer(100);

        // Copy image data for thread-safe export
        auto imageDataCopy = vtkSmartPointer<vtkImageData>::New();
        imageDataCopy->DeepCopy(g_pipeline->imageData);

        // Run export in background thread
        QFutureWatcher<int>* watcher = new QFutureWatcher<int>();

        QObject::connect(watcher, &QFutureWatcher<int>::finished, [=]() {
            int success = watcher->result();

            // Stop animation and hide loading indicator
            if (g_spinnerTimerId >= 0) {
                g_pipeline->interactor->DestroyTimer(g_spinnerTimerId);
                g_spinnerTimerId = -1;
            }
            g_exportInProgress = false;
            g_pipeline->loadingActor->SetVisibility(false);
            g_pipeline->window->Render();

            if (success) {
                std::cerr << "[INFO] STL export complete!\n";
                QMessageBox::information(nullptr, "Export Successful",
                    QString("STL file exported successfully to:\n%1").arg(filePath));
            } else {
                std::cerr << "[ERROR] STL export failed!\n";
                QMessageBox::critical(nullptr, "Export Failed",
                    QString("Failed to export STL file to:\n%1").arg(filePath));
            }

            watcher->deleteLater();
        });

        // Store filename as std::string to ensure it persists in the lambda
        std::string filePathStr = filePath.toStdString();

        QFuture<int> future = QtConcurrent::run([=]() {
            auto marchingCubes = vtkSmartPointer<vtkMarchingCubes>::New();
            marchingCubes->SetInputData(imageDataCopy);
            marchingCubes->SetValue(0, 800);
            marchingCubes->ComputeNormalsOn();
            marchingCubes->Update();

            auto numPolys = marchingCubes->GetOutput()->GetNumberOfPolys();
            std::cerr << "[INFO] Generated " << numPolys << " polygons\n";

            if (numPolys == 0) {
                std::cerr << "[ERROR] No polygons generated - check iso value\n";
                return 0;
            }

            auto stlWriter = vtkSmartPointer<vtkSTLWriter>::New();
            stlWriter->SetFileName(filePathStr.c_str());
            stlWriter->SetFileTypeToASCII();
            stlWriter->SetInputData(marchingCubes->GetOutput());
            int result = stlWriter->Write();

            std::cerr << "[INFO] STL write result: " << result << "\n";
            return result;
        });

        watcher->setFuture(future);
    }
};

static vtkSmartPointer<vtkSliderWidget> createSlider(
    vtkRenderWindowInteractor* interactor,
    const char* title,
    double minVal, double maxVal, double initVal,
    double x1, double y1, double x2, double y2,
    SliderCallback::SliderType type)
{
    auto rep = vtkSmartPointer<vtkSliderRepresentation2D>::New();
    rep->SetMinimumValue(minVal);
    rep->SetMaximumValue(maxVal);
    rep->SetValue(initVal);
    rep->SetTitleText(title);

    // Position (normalized viewport coords)
    rep->GetPoint1Coordinate()->SetCoordinateSystemToNormalizedDisplay();
    rep->GetPoint1Coordinate()->SetValue(x1, y1);
    rep->GetPoint2Coordinate()->SetCoordinateSystemToNormalizedDisplay();
    rep->GetPoint2Coordinate()->SetValue(x2, y2);

    // Styling
    rep->SetSliderLength(0.02);
    rep->SetSliderWidth(0.02);
    rep->SetTubeWidth(0.005);
    rep->SetEndCapLength(0.01);
    rep->SetEndCapWidth(0.02);
    rep->SetTitleHeight(0.015);
    rep->SetLabelHeight(0.012);

    // Colors
    rep->GetSliderProperty()->SetColor(0.4, 0.6, 0.8);
    rep->GetTubeProperty()->SetColor(0.2, 0.2, 0.22);
    rep->GetCapProperty()->SetColor(0.3, 0.3, 0.32);
    rep->GetSelectedProperty()->SetColor(0.5, 0.7, 0.9);
    rep->GetTitleProperty()->SetColor(0.85, 0.85, 0.85);
    rep->GetTitleProperty()->SetFontSize(10);
    rep->GetTitleProperty()->ShadowOff();
    rep->GetLabelProperty()->SetColor(0.7, 0.7, 0.7);

    auto widget = vtkSmartPointer<vtkSliderWidget>::New();
    widget->SetInteractor(interactor);
    widget->SetRepresentation(rep);
    widget->SetAnimationModeToAnimate();

    auto callback = vtkSmartPointer<SliderCallback>::New();
    callback->type = type;
    widget->AddObserver(vtkCommand::InteractionEvent, callback);

    widget->EnabledOn();
    return widget;
}

static void applyDarkTheme(QApplication& app) {
    QPalette dark;
    dark.setColor(QPalette::Window, QColor(30, 30, 32));
    dark.setColor(QPalette::WindowText, Qt::white);
    dark.setColor(QPalette::Base, QColor(25, 25, 28));
    dark.setColor(QPalette::Text, Qt::white);
    dark.setColor(QPalette::Button, QColor(45, 45, 50));
    dark.setColor(QPalette::ButtonText, Qt::white);
    dark.setColor(QPalette::Highlight, QColor(70, 130, 180));
    app.setPalette(dark);
}

static QString askForDicomDirectory(QWidget* parent = nullptr) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Select DICOM Directory");
    dialog.resize(700, 500);

    auto* layout = new QVBoxLayout(&dialog);
    auto* pathEdit = new QLineEdit(QDir::homePath());
    layout->addWidget(new QLabel("DICOM directory:"));
    layout->addWidget(pathEdit);

    auto* model = new QFileSystemModel(&dialog);
    model->setFilter(QDir::Dirs | QDir::NoDotAndDotDot);
    model->setRootPath("/");

    auto* tree = new QTreeView(&dialog);
    tree->setModel(model);
    tree->setRootIndex(model->index(QDir::homePath()));
    tree->setHeaderHidden(true);
    for (int i = 1; i < model->columnCount(); ++i) tree->hideColumn(i);
    layout->addWidget(tree, 1);

    auto* ok = new QPushButton("OK");
    auto* cancel = new QPushButton("Cancel");
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    layout->addLayout(buttons);

    QObject::connect(tree, &QTreeView::clicked, [&](const QModelIndex& idx) {
        pathEdit->setText(model->filePath(idx));
    });
    QObject::connect(ok, &QPushButton::clicked, [&]() {
        QFileInfo info(pathEdit->text());
        if (info.exists() && info.isDir()) dialog.accept();
    });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) return pathEdit->text();
    return {};
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    applyDarkTheme(app);

    std::cerr << "=== DICOM VOLUME VIEWER ===\n";

    QString dicomDir = askForDicomDirectory();
    if (dicomDir.isEmpty()) return 1;

    std::cerr << "[INFO] Directory: " << dicomDir.toStdString() << "\n";

    using PixelType = short;
    using ImageType = itk::Image<PixelType, 3>;

    auto gdcmIO = itk::GDCMImageIO::New();
    auto names = itk::GDCMSeriesFileNames::New();
    names->SetUseSeriesDetails(true);
    names->SetDirectory(dicomDir.toStdString());

    auto uids = names->GetSeriesUIDs();
    if (uids.empty()) {
        std::cerr << "No DICOM series found\n";
        return 1;
    }

    std::string bestUid;
    std::vector<std::string> bestFiles;
    std::cerr << "[INFO] Found " << uids.size() << " series:\n";
    for (const auto& uid : uids) {
        auto seriesFiles = names->GetFileNames(uid);
        std::cerr << "  Series: " << seriesFiles.size() << " files\n";
        if (seriesFiles.size() > bestFiles.size()) {
            bestUid = uid;
            bestFiles = seriesFiles;
        }
    }

    auto files = bestFiles;
    std::cerr << "[INFO] Using series with " << files.size() << " files\n";

    auto reader = itk::ImageSeriesReader<ImageType>::New();
    reader->SetImageIO(gdcmIO);
    reader->SetFileNames(files);
    reader->Update();

    auto image = reader->GetOutput();
    auto size = image->GetLargestPossibleRegion().GetSize();
    auto spacing = image->GetSpacing();

    std::cerr << "[ITK] Size: " << size[0] << " x " << size[1] << " x " << size[2] << "\n";

    Pipeline pipeline;
    g_pipeline = &pipeline;

    pipeline.imageData = vtkSmartPointer<vtkImageData>::New();
    pipeline.imageData->SetDimensions(size[0], size[1], size[2]);
    pipeline.imageData->SetSpacing(spacing[0], spacing[1], spacing[2]);
    pipeline.imageData->SetOrigin(0, 0, 0);
    pipeline.imageData->AllocateScalars(VTK_SHORT, 1);

    short* vtkPtr = static_cast<short*>(pipeline.imageData->GetScalarPointer());
    const short* itkPtr = image->GetBufferPointer();
    size_t numPixels = size[0] * size[1] * size[2];
    std::memcpy(vtkPtr, itkPtr, numPixels * sizeof(short));

    pipeline.imageData->GetScalarRange(pipeline.scalarRange);
    std::cerr << "[VTK] Scalar range: " << pipeline.scalarRange[0] << " to " << pipeline.scalarRange[1] << "\n";

    // Transfer functions
    pipeline.opacityFunc = vtkSmartPointer<vtkPiecewiseFunction>::New();
    pipeline.colorFunc = vtkSmartPointer<vtkColorTransferFunction>::New();

    auto gradientOpacity = vtkSmartPointer<vtkPiecewiseFunction>::New();
    gradientOpacity->AddPoint(0, 0.0);
    gradientOpacity->AddPoint(30, 0.1);
    gradientOpacity->AddPoint(60, 0.3);
    gradientOpacity->AddPoint(100, 0.6);
    gradientOpacity->AddPoint(200, 1.0);

    pipeline.volumeProperty = vtkSmartPointer<vtkVolumeProperty>::New();
    pipeline.volumeProperty->SetScalarOpacity(pipeline.opacityFunc);
    pipeline.volumeProperty->SetColor(pipeline.colorFunc);
    pipeline.volumeProperty->SetGradientOpacity(gradientOpacity);
    pipeline.volumeProperty->ShadeOn();
    pipeline.volumeProperty->SetInterpolationTypeToLinear();

    pipeline.volumeMapper = vtkSmartPointer<vtkGPUVolumeRayCastMapper>::New();
    pipeline.volumeMapper->SetInputData(pipeline.imageData);
    pipeline.volumeMapper->SetAutoAdjustSampleDistances(true);
    pipeline.volumeMapper->SetBlendModeToComposite();

    pipeline.volume = vtkSmartPointer<vtkVolume>::New();
    pipeline.volume->SetMapper(pipeline.volumeMapper);
    pipeline.volume->SetProperty(pipeline.volumeProperty);

    pipeline.renderer = vtkSmartPointer<vtkRenderer>::New();
    pipeline.renderer->SetBackground(0.06, 0.06, 0.08);
    pipeline.renderer->AddVolume(pipeline.volume);

    // Lighting - use camera-relative lights for consistent illumination during rotation
    // Headlight (follows camera direction)
    auto headLight = vtkSmartPointer<vtkLight>::New();
    headLight->SetLightTypeToHeadlight();
    headLight->SetIntensity(0.35);
    headLight->SetColor(1.0, 1.0, 1.0);
    pipeline.renderer->AddLight(headLight);

    // Key light (camera-relative, slightly to the right and up)
    auto keyLight = vtkSmartPointer<vtkLight>::New();
    keyLight->SetLightTypeToCameraLight();
    keyLight->SetPosition(1, 0.5, 1);
    keyLight->SetFocalPoint(0, 0, 0);
    keyLight->SetIntensity(0.4);
    keyLight->SetColor(1.0, 0.98, 0.95);
    pipeline.renderer->AddLight(keyLight);

    // Fill light (camera-relative, to the left)
    auto fillLight = vtkSmartPointer<vtkLight>::New();
    fillLight->SetLightTypeToCameraLight();
    fillLight->SetPosition(-1, 0.3, 0.8);
    fillLight->SetFocalPoint(0, 0, 0);
    fillLight->SetIntensity(0.25);
    fillLight->SetColor(0.9, 0.92, 1.0);
    pipeline.renderer->AddLight(fillLight);

    // Back/rim light (camera-relative, from behind)
    auto rimLight = vtkSmartPointer<vtkLight>::New();
    rimLight->SetLightTypeToCameraLight();
    rimLight->SetPosition(0, 0.5, -1);
    rimLight->SetFocalPoint(0, 0, 0);
    rimLight->SetIntensity(0.15);
    rimLight->SetColor(0.95, 0.95, 1.0);
    pipeline.renderer->AddLight(rimLight);

    pipeline.window = vtkSmartPointer<vtkRenderWindow>::New();
    pipeline.window->AddRenderer(pipeline.renderer);
    pipeline.window->SetWindowName("DICOM Volume Viewer");
    pipeline.window->SetSize(1400, 900);

    pipeline.interactor = vtkSmartPointer<vtkRenderWindowInteractor>::New();
    auto style = vtkSmartPointer<vtkInteractorStyleTrackballCamera>::New();
    pipeline.interactor->SetInteractorStyle(style);
    pipeline.interactor->SetRenderWindow(pipeline.window);

    // Initialize first
    updateTransferFunctions();
    pipeline.renderer->ResetCamera();
    pipeline.window->Render();
    pipeline.interactor->Initialize();

    // Create sliders on right side
    double sliderX1 = 0.85, sliderX2 = 0.98;
    double sMin = pipeline.scalarRange[0], sMax = pipeline.scalarRange[1];

    auto wcSlider = createSlider(pipeline.interactor, "Center",
        sMin, sMax, 300, sliderX1, 0.85, sliderX2, 0.85, SliderCallback::WindowCenter);

    auto wwSlider = createSlider(pipeline.interactor, "Width",
        1, sMax - sMin, 1500, sliderX1, 0.72, sliderX2, 0.72, SliderCallback::WindowWidth);

    auto fleshSlider = createSlider(pipeline.interactor, "Flesh",
        0, 1, 0, sliderX1, 0.59, sliderX2, 0.59, SliderCallback::Flesh);

    auto specSlider = createSlider(pipeline.interactor, "Specular",
        0, 1, 0.107, sliderX1, 0.46, sliderX2, 0.46, SliderCallback::Specular);

    auto ambSlider = createSlider(pipeline.interactor, "Ambient",
        0, 1, 0.15, sliderX1, 0.33, sliderX2, 0.33, SliderCallback::Ambient);

    auto diffSlider = createSlider(pipeline.interactor, "Diffuse",
        0, 1, 0.680, sliderX1, 0.20, sliderX2, 0.20, SliderCallback::Diffuse);

    // Export STL button (top-left, 0.7 opacity)
    auto buttonImage1 = vtkSmartPointer<vtkImageData>::New();
    auto buttonImage2 = vtkSmartPointer<vtkImageData>::New();
    int btnW = 100, btnH = 30;

    auto createButtonImage = [](vtkImageData* img, int w, int h,
                                 unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
        img->SetDimensions(w, h, 1);
        img->AllocateScalars(VTK_UNSIGNED_CHAR, 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                unsigned char* pixel = static_cast<unsigned char*>(img->GetScalarPointer(x, y, 0));
                pixel[0] = r; pixel[1] = g; pixel[2] = b; pixel[3] = a;
            }
        }
    };

    createButtonImage(buttonImage1, btnW, btnH, 60, 120, 180, 178);
    createButtonImage(buttonImage2, btnW, btnH, 80, 150, 210, 178);

    auto buttonRep = vtkSmartPointer<vtkTexturedButtonRepresentation2D>::New();
    buttonRep->SetNumberOfStates(2);
    buttonRep->SetButtonTexture(0, buttonImage1);
    buttonRep->SetButtonTexture(1, buttonImage2);

    int* winSize = pipeline.window->GetSize();
    double bounds[6] = {10.0, static_cast<double>(10 + btnW),
                        static_cast<double>(winSize[1] - 10 - btnH),
                        static_cast<double>(winSize[1] - 10), 0.0, 0.0};
    buttonRep->SetPlaceFactor(1);
    buttonRep->PlaceWidget(bounds);

    auto buttonWidget = vtkSmartPointer<vtkButtonWidget>::New();
    buttonWidget->SetInteractor(pipeline.interactor);
    buttonWidget->SetRepresentation(buttonRep);

    auto exportCallback = vtkSmartPointer<ExportSTLCallback>::New();
    buttonWidget->AddObserver(vtkCommand::StateChangedEvent, exportCallback);
    buttonWidget->EnabledOn();

    // Register spinner timer callback with interactor
    auto spinnerCallback = vtkSmartPointer<SpinnerTimerCallback>::New();
    pipeline.interactor->AddObserver(vtkCommand::TimerEvent, spinnerCallback);

    // Button label text
    auto buttonLabel = vtkSmartPointer<vtkTextActor>::New();
    buttonLabel->SetInput("Export STL");
    buttonLabel->GetTextProperty()->SetFontSize(14);
    buttonLabel->GetTextProperty()->SetColor(1.0, 1.0, 1.0);
    buttonLabel->GetTextProperty()->SetOpacity(0.7);
    buttonLabel->GetTextProperty()->SetBold(true);
    buttonLabel->SetPosition(20, winSize[1] - 30);
    pipeline.renderer->AddViewProp(buttonLabel);

    // Instructions text
    auto textActor = vtkSmartPointer<vtkTextActor>::New();
    textActor->SetInput("Drag sliders | Left-drag: Rotate | Scroll: Zoom | Middle: Pan");
    textActor->GetTextProperty()->SetFontSize(12);
    textActor->GetTextProperty()->SetColor(0.6, 0.6, 0.6);
    textActor->SetPosition(10, 10);
    pipeline.renderer->AddViewProp(textActor);

    // Loading indicator (positioned near sliders on right side, initially hidden)
    pipeline.loadingActor = vtkSmartPointer<vtkTextActor>::New();
    pipeline.loadingActor->SetInput("Exporting  |");
    pipeline.loadingActor->GetTextProperty()->SetFontSize(16);
    pipeline.loadingActor->GetTextProperty()->SetColor(0.4, 0.8, 1.0);
    pipeline.loadingActor->GetTextProperty()->SetBold(true);
    pipeline.loadingActor->GetPositionCoordinate()->SetCoordinateSystemToNormalizedDisplay();
    pipeline.loadingActor->GetPositionCoordinate()->SetValue(0.09, 0.95);
    pipeline.loadingActor->SetVisibility(false);
    pipeline.renderer->AddViewProp(pipeline.loadingActor);

    pipeline.window->Render();

    std::cerr << "=== VIEWER READY ===\n";

    // Start VTK event loop
    pipeline.interactor->Start();

    return 0;
}

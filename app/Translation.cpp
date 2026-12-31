#include "Translation.h"
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QTranslator>

void installChinese(QCoreApplication& app)
{
    auto* qt = new QTranslator(&app);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const auto directory = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
#else
    const auto directory = QLibraryInfo::location(QLibraryInfo::TranslationsPath);
#endif
    if (qt->load("qt_zh_CN", directory))
        app.installTranslator(qt);

    auto* catalog = new QTranslator(&app);
    if (catalog->load(":/i18n/BioVascular_zh_CN.qm"))
        app.installTranslator(catalog);
}

QString translatedError(const std::string& error)
{
    // Core, IO and MFEM stay independent of Qt. Preserve IDs as text, including 64-bit IDs.
    static const char* const messages[] = {
        QT_TRANSLATE_NOOP("MeshError", "Invalid thin volume parameters"),
        QT_TRANSLATE_NOOP("MeshError", "Expected point scalar Thickness"),
        QT_TRANSLATE_NOOP("MeshError", "Select triangle cells only"),
        QT_TRANSLATE_NOOP("MeshError", "Duplicate or degenerate triangle"),
        QT_TRANSLATE_NOOP("MeshError", "Non-manifold surface"),
        QT_TRANSLATE_NOOP("MeshError", "Non-orientable surface"),
        QT_TRANSLATE_NOOP("MeshError", "No Z extent in selection"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid local thickness"),
        QT_TRANSLATE_NOOP("MeshError", "Folded wall layer"),
        QT_TRANSLATE_NOOP("MeshError", "Overlapping wall elements"),
        QT_TRANSLATE_NOOP("MeshError", "1D artery requires a matching RCR outlet"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid 1D artery"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid 1D coefficients"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid or incomplete pulse project"),
        QT_TRANSLATE_NOOP("MeshError", "Unsupported pulse project version"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid batch settings or temporary directory"),
        QT_TRANSLATE_NOOP("MeshError", "Pulse worker failed"),
        QT_TRANSLATE_NOOP("MeshError", "Cancelled"),
        QT_TRANSLATE_NOOP("MeshError", "Project scenario limit reached"),
        QT_TRANSLATE_NOOP("MeshError", "Incomplete vessel tags"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid vessel region"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid vessel interface or interior face"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid vessel boundary"),
        QT_TRANSLATE_NOOP("MeshError", "Missing vessel boundary"),
        QT_TRANSLATE_NOOP("MeshError", "Vessel port has no free velocity node"),
        QT_TRANSLATE_NOOP("MeshError", "Missing vessel region"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid outlet pressure"),
        QT_TRANSLATE_NOOP("MeshError", "Wrong waveform CSV header"),
        QT_TRANSLATE_NOOP("MeshError", "Cannot open waveform CSV"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid waveform samples"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid pulse boundary"),
        QT_TRANSLATE_NOOP("MeshError", "Expected a closed waveform starting at zero seconds"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid Windkessel parameters"),
        QT_TRANSLATE_NOOP("MeshError", "Inlet flow constraint failed"),
        QT_TRANSLATE_NOOP("MeshError", "Below quality limit at cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Clamp one end of the tube"),
        QT_TRANSLATE_NOOP("MeshError", "Could not read a nonempty mesh"),
        QT_TRANSLATE_NOOP("MeshError", "Degenerate cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Duplicate cell ID %1"),
        QT_TRANSLATE_NOOP("MeshError", "Duplicate connectivity in cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Duplicate node ID %1"),
        QT_TRANSLATE_NOOP("MeshError", "Elasticity solve did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Inverted lumen element"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid branch boundary tags"),
        QT_TRANSLATE_NOOP("MeshError", "Incomplete lumen interface"),
        QT_TRANSLATE_NOOP("MeshError", "Stokes solve did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid pulse settings"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid flow parameters"),
        QT_TRANSLATE_NOOP("MeshError", "Expected a generated hollow tube"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid wall pressure field"),
        QT_TRANSLATE_NOOP("MeshError", "Wall iteration did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Navier-Stokes linear solve did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Picard iteration did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid electromagnetic inputs"),
        QT_TRANSLATE_NOOP("MeshError", "Electric potential solve did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid Carreau-Yasuda parameters"),
        QT_TRANSLATE_NOOP("MeshError", "Dynamic coupling requires a solid wall and valid parameters"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid wall displacement"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid unloaded wall element"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid deformation in hyperelastic wall"),
        QT_TRANSLATE_NOOP("MeshError", "Hyperelastic wall tangent is singular"),
        QT_TRANSLATE_NOOP("MeshError", "Hyperelastic wall did not converge; residual / tolerance: %1"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid hyperelastic wall material or reference pressure"),
        QT_TRANSLATE_NOOP("MeshError", "Hyperelastic wall needs a loaded lumen and fixed and free nodes"),
        QT_TRANSLATE_NOOP("MeshError", "Wall prestress initialization did not converge"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid hyperelastic wall load"),
        QT_TRANSLATE_NOOP("MeshError", "Expected 2 to 128 centerline points and positive radius and thickness"),
        QT_TRANSLATE_NOOP("MeshError", "Consecutive centerline points must be distinct and finite"),
        QT_TRANSLATE_NOOP("MeshError", "Centerline contains an unresolved turn"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid lesion interval, radius change or angle"),
        QT_TRANSLATE_NOOP("MeshError", "Undefined centerline tangent"),
        QT_TRANSLATE_NOOP("MeshError", "Centerline turns more than 90 degrees between sections"),
        QT_TRANSLATE_NOOP("MeshError", "Overlapping lesions close the lumen"),
        QT_TRANSLATE_NOOP("MeshError", "Centerline or lesion parameters invert or degenerate a tetrahedron"),
        QT_TRANSLATE_NOOP("MeshError", "Expected finite numeric values"),
        QT_TRANSLATE_NOOP("MeshError", "Expected x, y, z on each centerline line"),
        QT_TRANSLATE_NOOP("MeshError", "Expected center, width, radius change and optional angle on each lesion line"),
        QT_TRANSLATE_NOOP("MeshError", "Select an existing lesion for the scan"),
        QT_TRANSLATE_NOOP("MeshError", "Scan multipliers must be nonnegative"),
        QT_TRANSLATE_NOOP("MeshError", "Enter 1 to 24 scan multipliers"),
        QT_TRANSLATE_NOOP("MeshError", "Dynamic wall did not converge at step %1"),
        QT_TRANSLATE_NOOP("MeshError", "Solve cancelled"),
        QT_TRANSLATE_NOOP("MeshError", "Empty tetrahedral mesh"),
        QT_TRANSLATE_NOOP("MeshError", "Expected a VTU, VTP or STL file"),
        QT_TRANSLATE_NOOP("MeshError", "Expected a linear tetrahedron at cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Expected a positive bore radius and nonnegative pressure"),
        QT_TRANSLATE_NOOP("MeshError", "Expected degree >= 0 and u in [0, 1]"),
        QT_TRANSLATE_NOOP("MeshError", "Expected one integer ID per node and cell"),
        QT_TRANSLATE_NOOP("MeshError", "Expected positive finite radius and wall thickness"),
        QT_TRANSLATE_NOOP("MeshError", "ID count does not match mesh size"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid connectivity at cell index %1"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid deformation size or quality limit"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid material or traction"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid node index in cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid radius reduction"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid section coordinates"),
        QT_TRANSLATE_NOOP("MeshError", "Invalid tetrahedron %1"),
        QT_TRANSLATE_NOOP("MeshError", "Mesh exceeds MFEM index range"),
        QT_TRANSLATE_NOOP("MeshError", "No movable nodes in this interval"),
        QT_TRANSLATE_NOOP("MeshError", "Non-finite coordinates"),
        QT_TRANSLATE_NOOP("MeshError", "Non-finite coordinates at node %1"),
        QT_TRANSLATE_NOOP("MeshError", "Non-finite point at index %1"),
        QT_TRANSLATE_NOOP("MeshError", "Orientation change at cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Repeated node in cell %1"),
        QT_TRANSLATE_NOOP("MeshError", "Tube boundary groups do not match the requested geometry"),
        QT_TRANSLATE_NOOP("MeshError", "Tube topology changed since creation"),
    };
    const auto text = QString::fromStdString(error);
    for (const char* message : messages)
    {
        const auto key = QString::fromLatin1(message);
        if (text == key)
            return QCoreApplication::translate("MeshError", message);
        if (key.endsWith("%1") && text.startsWith(key.left(key.size() - 2)))
            return QCoreApplication::translate("MeshError", message).arg(text.mid(key.size() - 2));
    }
    return text;
}

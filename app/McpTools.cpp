#include "McpTools.h"
#include "MeshQuality.h"
#include <QApplication>
#include <QComboBox>
#include <cmath>
#include <stdexcept>

static QJsonObject number(double low, double high, double step)
{
    return {{"type", "number"}, {"minimum", low}, {"maximum", high}, {"multipleOf", step}};
}

static QJsonObject tool(QString name, QString description, QJsonObject properties = {}, QJsonArray required = {})
{
    return {{"name", name}, {"description", description},
            {"inputSchema", QJsonObject{{"type", "object"}, {"properties", properties},
                                        {"required", required}, {"additionalProperties", false}}}};
}

McpTools::McpTools(const WorkbenchContext& context) : context(context)
{
    QJsonArray types{"solid_tube", "solid_branch", "hollow_tube", "hollow_branch"};
    QJsonArray solvers{"tension", "pressure", "stokes_fsi", "two_way_fsi"};
    const auto pressure = number(0, 1e6, 0.001);
    list = {
        tool("get_model_info", "Inspect active mesh and solver availability."),
        tool("get_mesh_quality", "Evaluate tetrahedral mesh quality."),
        tool("create_vessel", "Replace current model. Solid samples have fixed dimensions. Hollow defaults: radius 1 mm, wall 0.2 mm, branch radius 0.7 mm, angle 75 degrees.",
             {{"type", QJsonObject{{"type", "string"}, {"enum", types}}},
              {"inner_radius_mm", number(0.1, 5, 0.01)}, {"wall_mm", number(0.01, 2, 0.01)},
              {"branch_radius_mm", number(0.1, 5, 0.01)}, {"angle_deg", number(30, 150, 1)}}, {"type"}),
        tool("set_material", "Update one or more properties. Fluid inputs require a hollow vessel.",
             {{"young_mpa", number(0.001, 1e9, 0.001)}, {"poisson", number(-0.99, 0.49, 0.001)},
              {"viscosity_pa_s", number(1e-6, 1e6, 1e-6)}, {"density_kg_m3", number(1e-6, 1e6, 1e-6)}}),
        tool("set_boundary_conditions", "Set traction for solid tube or pressures for hollow models. outlet_mmhg controls the left outlet on branches. Uniform pressure uses inlet only.",
             {{"traction_mpa", number(-1e6, 1e6, 0.001)}, {"inlet_mmhg", pressure},
              {"outlet_mmhg", pressure}, {"right_outlet_mmhg", pressure}}),
        tool("run_solver", "Run synchronously and display results. Tension for solid tube, remaining modes for hollow models. Solid branch has no solver.",
             {{"solver", QJsonObject{{"type", "string"}, {"enum", solvers}}}}, {"solver"}),
        tool("get_solver_status", "Read solver state, last error and live iterations during two-way coupling."),
        tool("get_results", "Read current peak displacement, stress and available flow metrics.")
    };
}

QJsonObject McpTools::modelInfo() const
{
    const auto& mesh = context.mesh;
    QString type = "other";
    if (mesh.points.empty())
        type = "empty";
    else if (origin == MeshOrigin::Tube)
        type = "solid_tube";
    else if (origin == MeshOrigin::Branch)
        type = "solid_branch";
    else if (context.simulation && mesh.vessel.empty() && !context.areaFormat.isEmpty())
        type = mesh.branchPorts.empty() ? "hollow_tube" : "hollow_branch";
    return {{"type", type}, {"nodes", int(mesh.points.size())}, {"tetrahedra", int(mesh.cells.size())},
            {"unsaved", context.host.hasUnsavedChanges()}, {"multiphysics_loaded", context.simulation != nullptr}};
}

QJsonObject McpTools::call(const QString& name, const QJsonObject& p)
{
    // Validate the entire request against the published schema before changing UI values.
    QJsonObject schema;
    for (const auto& entry : list)
        if (entry.toObject().value("name") == name)
            schema = entry.toObject().value("inputSchema").toObject();
    if (schema.isEmpty())
        throw std::invalid_argument("Unknown tool.");
    for (const auto& key : schema.value("required").toArray())
        if (!p.contains(key.toString()))
            throw std::invalid_argument("Missing required argument.");
    const auto properties = schema.value("properties").toObject();
    for (auto it = p.begin(); it != p.end(); ++it)
    {
        const auto rule = properties.value(it.key()).toObject();
        if (rule.value("type") == "number")
        {
            const double value = it.value().toDouble();
            const double units = value / rule.value("multipleOf").toDouble();
            if (it.value().isDouble() && value >= rule.value("minimum").toDouble() &&
                value <= rule.value("maximum").toDouble() && std::abs(units - std::round(units)) < 0.0005)
                continue;
        }
        else if (rule.value("enum").toArray().contains(it.value()))
            continue;
        throw std::invalid_argument(("Invalid argument: " + it.key()).toStdString());
    }

    if (name == "get_model_info")
        return modelInfo();
    if (name == "get_mesh_quality")
    {
        const auto& mesh = context.mesh;
        if (mesh.cells.empty())
            throw std::runtime_error("No tetrahedra.");
        double minimum = 1, maximum = 0;
        int invalid = 0;
        for (size_t i = 0; i < mesh.cells.size(); ++i)
        {
            const auto q = bio::evaluateQuality(mesh.tetrahedron(i));
            minimum = std::min(minimum, q.scaledJacobian);
            maximum = std::max(maximum, q.edgeRatio);
            if (q.degenerate || q.determinant <= 0)
                ++invalid;
        }
        return {{"min_scaled_jacobian", minimum}, {"max_edge_ratio", maximum}, {"invalid_cells", invalid}};
    }
    if (QApplication::activeModalWidget() && name != "get_solver_status")
        throw std::runtime_error("Close the active dialog first.");
    if (name == "create_vessel")
    {
        if (context.host.hasUnsavedChanges())
            throw std::runtime_error("Save or discard pending edits in BioVascular first.");
        const QString type = p.value("type").toString();
        if (type.startsWith("solid"))
        {
            if (p.size() != 1)
                throw std::invalid_argument("Solid samples have fixed dimensions.");
            const bool branch = type == "solid_branch";
            context.modelType->setCurrentIndex(branch ? 1 : 0);
            if (branch)
                context.host.loadBranch();
            else
                context.host.loadSample();
            return modelInfo();
        }
        if (type == "hollow_tube" && (p.contains("angle_deg") || p.contains("branch_radius_mm")))
            throw std::invalid_argument("Branch parameters require hollow_branch.");
    }
    if (!context.simulation)
        throw std::runtime_error("Multiphysics plugin unavailable.");
    if (name == "create_vessel")
    {
        if (!context.simulation->createVessel(p.value("type") == "hollow_branch", p))
            throw std::runtime_error("Model replacement cancelled.");
        return modelInfo();
    }
    return context.simulation->simulation(name, p);
}

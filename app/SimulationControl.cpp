#include "SolidPages.h"
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QTabWidget>
#include <stdexcept>

bool SolidPages::createVessel(bool branch, const QJsonObject& p)
{
    modelType->setCurrentIndex(branch ? 3 : 2);
    profile->setCurrentIndex(0);
    radius->setValue(p.value("inner_radius_mm").toDouble(1));
    thickness->setValue(p.value("wall_mm").toDouble(0.2));
    layerCount->setValue(p.value("wall_layers").toInt(2));
    layerGrowth->setValue(p.value("wall_growth").toDouble(1));
    layerDirection->setCurrentIndex(p.value("wall_reverse").toBool() ? 1 : 0);
    if (branch)
    {
        branchRadius->setValue(p.value("branch_radius_mm").toDouble(0.7));
        branchAngle->setValue(p.value("angle_deg").toDouble(75));
    }
    return createHollowModel();
}

QJsonObject SolidPages::simulation(const QString& operation, const QJsonObject& p)
{
    const bool ready = tabs->isTabEnabled(resultsPage);
    if (operation == "get_solver_status")
    {
        const QString state = solving ? "running" : !solveError.isEmpty() ? "failed" :
                              ready ? "completed" : "idle";
        QJsonObject status{{"state", state}, {"error", solveError}};
        if (activeProgress && solving)
        {
            status.insert("wall_step", activeProgress->wallStep.load());
            status.insert("picard_step", activeProgress->flowStep.load());
            status.insert("wall_residual", activeProgress->wallResidual.load());
            status.insert("velocity_residual", activeProgress->velocityResidual.load());
        }
        return status;
    }
    if (solving || !tabs->isTabEnabled(calculationPage) || !source.vessel.empty())
        throw std::runtime_error("Select a generated solid straight or hollow vessel with an idle solver.");

    if (operation == "set_material")
    {
        if (p.isEmpty() || (!isHollow() && (p.contains("viscosity_pa_s") || p.contains("density_kg_m3"))))
            throw std::invalid_argument("Specify applicable material parameters.");
        young->setValue(p.value("young_mpa").toDouble(young->value()));
        poisson->setValue(p.value("poisson").toDouble(poisson->value()));
        viscosity->setValue(p.value("viscosity_pa_s").toDouble(viscosity->value()));
        density->setValue(p.value("density_kg_m3").toDouble(density->value()));
        return {{"young_mpa", young->value()}, {"poisson", poisson->value()},
                {"viscosity_pa_s", viscosity->value()}, {"density_kg_m3", density->value()}};
    }
    if (operation == "set_boundary_conditions")
    {
        if (!isHollow())
        {
            if (!p.contains("traction_mpa") || p.size() != 1)
                throw std::invalid_argument("Solid tension requires traction_mpa only.");
            traction->setValue(p.value("traction_mpa").toDouble());
            return {{"traction_mpa", traction->value()}};
        }
        if (p.isEmpty() || p.contains("traction_mpa") ||
            (source.branchPorts.empty() && p.contains("right_outlet_mmhg")))
            throw std::invalid_argument("Specify pressure inputs matching the vessel.");
        traction->setValue(p.value("inlet_mmhg").toDouble(traction->value()));
        outlet->setValue(p.value("outlet_mmhg").toDouble(outlet->value()));
        rightOutlet->setValue(p.value("right_outlet_mmhg").toDouble(rightOutlet->value()));
        QJsonObject values{{"inlet_mmhg", traction->value()}, {"outlet_mmhg", outlet->value()}};
        if (!source.branchPorts.empty())
            values.insert("right_outlet_mmhg", rightOutlet->value());
        return values;
    }

    const QStringList modes{"pressure", "stokes_fsi", "two_way_fsi"};
    if (operation == "run_solver")
    {
        const QString name = p.value("solver").toString();
        const int index = modes.indexOf(name);
        if (isHollow() ? index < 0 : name != "tension")
            throw std::invalid_argument("Solver incompatible with this vessel.");
        mode->setCurrentIndex(isHollow() ? index : 0);
        solve();
        if (!solveError.isEmpty())
            throw std::runtime_error(solveError.toStdString());
    }

    // Read the current geometry in the same display units as the results page.
    if (!tabs->isTabEnabled(resultsPage) || result.displacement.empty() || mode->currentIndex() > 2)
        throw std::runtime_error("No current supported result. Run the solver first.");
    const auto peaks = result.peaks();
    QJsonObject data{{"solver", isHollow() ? modes.at(mode->currentIndex()) : QString("tension")},
                     {"max_displacement_mm", peaks[0]},
                     {isHollow() ? "max_von_mises_kpa" : "max_von_mises_mpa", peaks[1]}};
    if (!flow.velocity.empty())
    {
        double speed = 0;
        for (const auto& velocity : flow.velocity)
            speed = std::max(speed, velocity.norm());
        data.insert("max_speed_cm_s", speed);
        data.insert("inlet_ml_min", flow.inletFlow);
        data.insert("outlet_ml_min", flow.outletFlow);
        data.insert("coupling_iterations", flow.iterations);
        data.insert("residual", flow.residual);
        if (!source.branchPorts.empty())
        {
            data.insert("left_ml_min", flow.leftFlow);
            data.insert("right_ml_min", flow.rightFlow);
        }
    }
    return data;
}

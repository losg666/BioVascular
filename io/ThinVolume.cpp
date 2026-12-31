#include "ThinVolume.h"
#include "MeshQuality.h"
#include "VesselMesh.h"
#include <Eigen/Geometry>
#include <vtkCellData.h>
#include <vtkDataArray.h>
#include <vtkIdList.h>
#include <vtkIntArray.h>
#include <vtkPointData.h>
#include <vtkPolyData.h>
#include <vtkStaticCellLocator.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace bio
{
namespace
{
using Vector = Eigen::Vector3d;
using Edge = std::pair<std::size_t, std::size_t>;
struct Link
{
    std::size_t face;
    bool forward;
};

// A separating axis for two tetrahedra is a face normal or the cross product
// of two edges. Shared faces, edges and vertices may touch without overlap.
bool separated(const Tetrahedron& a, const Tetrahedron& b, const Vector& axis, double eps)
{
    double loA = 0, hiA = 0, loB = axis.dot(b[0]-a[0]), hiB = loB;
    for (int i = 1; i < 4; ++i)
    {
        const double x = axis.dot(a[i]-a[0]), y = axis.dot(b[i]-a[0]);
        loA = std::min(loA,x);
        hiA = std::max(hiA,x);
        loB = std::min(loB,y);
        hiB = std::max(hiB,y);
    }
    const double norm = axis.norm();
    return norm > 0 && std::min(hiA-loB,hiB-loA) <= eps*norm;
}

bool overlap(const Tetrahedron& a, const Tetrahedron& b)
{
    const double eps = 1e-11 * std::max((a[1]-a[0]).norm(), (b[1]-b[0]).norm());
    for (const auto* t : {&a,&b})
        for (int i = 0; i < 4; ++i)
        {
            const auto& p = (*t)[i];
            if (separated(a,b,((*t)[(i+1)%4]-p).cross((*t)[(i+2)%4]-p),eps))
                return false;
        }
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < i; ++j)
            for (int k = 0; k < 4; ++k)
                for (int l = 0; l < k; ++l)
                    if (separated(a,b,(a[i]-a[j]).cross(b[k]-b[l]),eps))
                        return false;
    return true;
}

void checkIntersections(const VtkMesh& mesh)
{
    vtkNew<vtkStaticCellLocator> locator;
    locator->SetDataSet(mesh.data);
    locator->BuildLocator();
    vtkNew<vtkIdList> nearby;
    for (vtkIdType i = 0; i < mesh.data->GetNumberOfCells(); ++i)
    {
        double bounds[6];
        mesh.data->GetCellBounds(i,bounds);
        locator->FindCellsWithinBounds(bounds,nearby);
        const auto a = mesh.volume.tetrahedron(i);
        for (vtkIdType n = 0; n < nearby->GetNumberOfIds(); ++n)
        {
            const auto j = nearby->GetId(n);
            if (j < i && overlap(a,mesh.volume.tetrahedron(j)))
                throw std::invalid_argument("Overlapping wall elements");
        }
    }
}
}

ThinVolume extrudeSurface(vtkPolyData* source, const ThinOptions& options)
{
    if (!source || !source->GetNumberOfCells() || options.smoothing < 0 || options.smoothing > 20 ||
        !std::isfinite(options.edgeLimit) || options.edgeLimit < 0)
        throw std::invalid_argument("Invalid thin volume parameters");
    const auto fractions = options.layers.offsets(1);
    const auto width = fractions.size();
    auto* field = source->GetPointData()->GetArray("Thickness");
    if (options.mode == ThicknessMode::PointData && (!field || field->GetNumberOfComponents() != 1 ||
        field->GetNumberOfTuples() != source->GetNumberOfPoints()))
        throw std::invalid_argument("Expected point scalar Thickness");

    std::vector<Face> faces;
    std::map<Edge,std::vector<Link>> edges;
    std::vector<vtkIdType> original;
    std::map<vtkIdType,std::size_t> local;
    std::set<Face> unique;
    Positions points;
    vtkNew<vtkIdList> ids;
    const auto count = options.selection.empty() ? std::size_t(source->GetNumberOfCells()) : options.selection.size();
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto id = options.selection.empty() ? i : options.selection[i];
        if (id >= std::size_t(source->GetNumberOfCells()) || source->GetCellType(id) != VTK_TRIANGLE)
            throw std::invalid_argument("Select triangle cells only");
        source->GetCellPoints(id,ids);
        Face face;
        for (int k = 0; k < 3; ++k)
        {
            const auto node = ids->GetId(k);
            auto [it, added] = local.emplace(node,points.size());
            if (added)
            {
                Vector p;
                source->GetPoint(node,p.data());
                points.push_back(p);
                original.push_back(node);
            }
            face[k] = it->second;
        }
        auto key = face;
        std::sort(key.begin(),key.end());
        if (!unique.insert(key).second || key[0] == key[1] || key[1] == key[2])
            throw std::invalid_argument("Duplicate or degenerate triangle");
        faces.push_back(face);
        for (int k = 0; k < 3; ++k)
        {
            const auto x = face[k], y = face[(k+1)%3];
            auto& owners = edges[std::minmax(x,y)];
            owners.push_back({i,x<y});
            if (owners.size() > 2)
                throw std::invalid_argument("Non-manifold surface");
        }
    }

    // Propagate winding across common edges. For a closed component the signed
    // volume determines outside. Open patches follow their first triangle.
    std::vector<int> sign(count);
    std::vector<std::vector<std::size_t>> neighbors(points.size());
    std::vector<int> ends(points.size());
    for (const auto& [pair,owners] : edges)
    {
        const auto [a,b] = pair;
        neighbors[a].push_back(b);
        neighbors[b].push_back(a);
        if (owners.size() == 1 && (++ends[a] > 2 || ++ends[b] > 2))
            throw std::invalid_argument("Non-manifold surface");
    }
    std::vector<std::size_t> component(points.size(),count);
    for (std::size_t seed = 0; seed < count; ++seed)
    {
        if (sign[seed]) continue;
        sign[seed] = 1;
        std::vector<std::size_t> queue{seed};
        bool closed = true;
        double volume = 0;
        const auto& origin = points[faces[seed][0]];
        for (std::size_t n = 0; n < queue.size(); ++n)
        {
            const auto i = queue[n];
            const auto& f = faces[i];
            volume += sign[i]*(points[f[0]]-origin).dot((points[f[1]]-origin).cross(points[f[2]]-origin));
            for (int k = 0; k < 3; ++k)
            {
                const auto x = f[k], y = f[(k+1)%3];
                if (component[x] != count && component[x] != seed)
                    throw std::invalid_argument("Non-manifold surface");
                component[x] = seed;
                const auto& links = edges.at(std::minmax(x,y));
                if (links.size() == 1)
                {
                    closed = false;
                    continue;
                }
                const auto other = links[links[0].face == i ? 1 : 0];
                const int expected = other.forward == (x < y) ? -sign[i] : sign[i];
                if (!sign[other.face]) queue.push_back(other.face);
                else if (sign[other.face] != expected)
                    throw std::invalid_argument("Non-orientable surface");
                sign[other.face] = expected;
            }
        }
        if (closed && volume < 0)
            for (auto i : queue) sign[i] *= -1;
    }

    Positions normals(points.size(),Vector::Zero());
    for (std::size_t i = 0; i < count; ++i)
    {
        auto& f = faces[i];
        if (sign[i] < 0) std::swap(f[1],f[2]);
        const Vector normal = (points[f[1]]-points[f[0]]).cross(points[f[2]]-points[f[0]]);
        if (!(normal.norm() > 0)) throw std::invalid_argument("Duplicate or degenerate triangle");
        for (auto v : f) normals[v] += normal;
    }
    for (auto& normal : normals) normal.normalize();
    for (int pass = 0; pass < options.smoothing; ++pass)
    {
        Positions next = normals;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            Vector sum = Vector::Zero();
            for (auto j : neighbors[i]) sum += normals[j];
            next[i] = (normals[i] + sum/double(neighbors[i].size())).normalized();
        }
        normals.swap(next);
    }

    ThinVolume result;
    auto& mesh = result.mesh.volume;
    const double shift = options.side == OffsetSide::Inward ? 1 : options.side == OffsetSide::Both ? 0.5 : 0;
    double low = points.front().z(), high = low;
    for (const auto& p : points)
    {
        low = std::min(low,p.z());
        high = std::max(high,p.z());
    }
    if (options.mode == ThicknessMode::LinearZ && !(high > low))
        throw std::invalid_argument("No Z extent in selection");
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        double h = options.thickness;
        if (options.mode == ThicknessMode::PointData) h = field->GetComponent(original[i],0);
        if (options.mode == ThicknessMode::LinearZ)
            h = std::lerp(h,options.endThickness,(points[i].z()-low)/(high-low));
        if (!(h > 0 && std::isfinite(h))) throw std::invalid_argument("Invalid local thickness");
        if (options.edgeLimit > 0)
        {
            const double requested = h;
            for (auto j : neighbors[i])
                h = std::min(h,options.edgeLimit*(points[j]-points[i]).norm());
            if (h < requested) ++result.limited;
        }
        if (i == 0 || h < result.minThickness) result.minThickness = h;
        result.maxThickness = std::max(result.maxThickness,h);
        for (double t : fractions)
        {
            mesh.points.push_back(points[i] + (t-shift)*h*normals[i]);
            mesh.nodeIds.push_back(mesh.points.size());
        }
    }

    vtkNew<vtkIntArray> tags;
    tags->SetName("ThinFaceTags");
    tags->SetNumberOfComponents(4);
    for (auto f : faces)
    {
        // Sort each prism by global column index to guarantee identical side
        // diagonals. Correct only the sorting parity, never a geometric fold.
        const bool flip = ((f[0]>f[1]) + (f[0]>f[2]) + (f[1]>f[2])) % 2;
        std::sort(f.begin(),f.end());
        for (std::size_t layer = 0; layer+1 < width; ++layer)
        {
            const auto a = width*f[0]+layer, b = width*f[1]+layer, c = width*f[2]+layer;
            const TetCell prism[] = {{a,b,c,c+1},{a,b,c+1,b+1},{a,a+1,b+1,c+1}};
            for (auto cell : prism)
            {
                if (flip) std::swap(cell[0],cell[1]);
                mesh.cells.push_back(cell);
                mesh.cellIds.push_back(mesh.cells.size());
                const auto q = evaluateQuality(mesh.tetrahedron(mesh.cells.size()-1));
                if (!(q.scaledJacobian > 0)) throw std::invalid_argument("Folded wall layer");
                result.minJacobian = std::min(result.minJacobian,q.scaledJacobian);
                result.maxEdgeRatio = std::max(result.maxEdgeRatio,q.edgeRatio);
                int labels[4]{};
                for (int k = 0; k < 4; ++k)
                {
                    const auto [x,y,z] = oppositeFace(cell,k);
                    if (x%width == y%width && y%width == z%width)
                    {
                        if (x%width == 0) labels[k] = 1;
                        if (x%width == width-1) labels[k] = 2;
                    }
                    else if ((x/width == y/width || y/width == z/width) &&
                             edges.at({x/width,z/width}).size() == 1)
                        labels[k] = 3;
                }
                tags->InsertNextTypedTuple(labels);
            }
        }
    }
    result.mesh.data = makeGrid(mesh);
    result.mesh.data->GetCellData()->AddArray(tags);
    checkIntersections(result.mesh);
    return result;
}
}

#include "UnitQuadTestCase.hpp"
#include "CSysSolve.hpp"
#include "CMatrixVectorProduct.hpp"
#include "CPreconditioner.hpp"
#include <fstream>
#include <stdexcept>

using Vec = CSysVector<double>;
static double coefficient(unsigned long i) { return 1.0 + 0.05 * (i % 7); }

struct Product final : CMatrixVectorProduct<double> {
  void operator()(const Vec& x, Vec& y) const override {
    for (auto i = 0ul; i < x.GetLocSize(); ++i) y[i] = coefficient(i) * x[i];
  }
};
struct Scale final : CPreconditioner<double> {
  bool identity = false;
  bool IsIdentity() const override { return identity; }
  void operator()(const Vec& x, Vec& y) const override {
    for (auto i = 0ul; i < x.GetLocSize(); ++i) y[i] = x[i] / (1.0 + .03 * (i % 7));
  }
};

static void checkFactorization(std::ofstream& out) {
  UnitQuadTestCase grid;
  grid.AddOption("LINEAR_SOLVER_PREC= ILU");
  grid.AddOption("LINEAR_SOLVER= FGMRES");
  grid.AddOption("TIME_DISCRE_FLOW= EULER_IMPLICIT");
  grid.InitConfig();
  grid.InitGeometry();
  grid.InitSolver();
  if (grid.geometry->GetnDim() != 3) throw std::runtime_error("Expected a 3D grid");
  auto* flow = grid.solver[FLOW_SOL];
  auto& matrix = flow->Jacobian;
  const auto n = grid.geometry->GetnPoint();
  const auto nvar = flow->GetnVar();
  Vec b(n,n,nvar), x(n,n,nvar), residual(n,n,nvar);
  CSysMatrixVectorProduct<double> product(matrix,grid.geometry.get(),grid.config.get());
  CILUPreconditioner<double> preconditioner(matrix,grid.geometry.get(),grid.config.get());
  for (auto diagonal : {5.,4.}) {
    matrix.SetValZero();
    for (auto i = 0ul; i < n; ++i) matrix.SetVal2Diag(i,diagonal);
    for (auto e = 0ul; e < grid.geometry->GetnEdge(); ++e) {
      const auto a = grid.geometry->edges->GetNode(e,0), c = grid.geometry->edges->GetNode(e,1);
      for (auto j = 0u; j < nvar; ++j) {
        matrix.GetBlock(a,c)[j*(nvar+1)] = -.1;
        matrix.GetBlock(c,a)[j*(nvar+1)] = -.2;
      }
    }
    for (auto i = 0ul; i < b.GetLocSize(); ++i) {
      b[i] = 1.0 + .05 * (i % 11);
      x[i] = 0.;
    }
    preconditioner.Build();
    double res = 0;
    const auto steps = flow->System.FGMRES_LinSolver(b,x,product,preconditioner,1.e-9,20,res,false,grid.config.get());
    product(x,residual);
    residual -= b;
    const auto norm = residual.norm();
    if (!steps || !(norm < 1.e-8*b.norm())) throw std::runtime_error("ILU residual");
    std::cout << "ILU steps=" << steps << " norm=" << norm << std::endl;
    out.write(reinterpret_cast<const char*>(&x[0]), sizeof(double)*x.GetLocSize());
  }
#ifdef RETIRE_DONOR
  matrix.ReleaseHostValues();
  flow->System.ReleaseKrylovBasis();
#endif
}

static void check(const char* path) {
  std::ofstream out(path, std::ios::binary);
  out.exceptions(std::ios::badbit | std::ios::failbit);
  checkFactorization(out);
  constexpr unsigned long blocks = 100000;
  Vec b(blocks, blocks, 5), x(blocks, blocks, 5);
  CSysSolve<double> solver;
  Product product;
  Scale preconditioner;
  struct Call { unsigned long m; bool identity, solved; };
  for (auto test : {Call{2,true,false}, Call{20,false,false}, Call{20,false,true}, Call{6,false,false},
                    Call{21,true,false}, Call{21,false,false}}) {
    for (auto i = 0ul; i < b.GetLocSize(); ++i) {
      b[i] = 1.0 + .05 * (i % 11);
      x[i] = test.solved ? 1.0 : 0.;
    }
    if (test.solved) product(x,b);
    preconditioner.identity = test.identity;
    double res = 0;
    const auto n = solver.FGMRES_LinSolver(b,x,product,preconditioner,1.e-4,test.m,res,false,nullptr);
    double maxErr = 0;
    for (auto i = 0ul; i < b.GetLocSize(); ++i)
      maxErr = std::max(maxErr, std::abs(coefficient(i) * x[i] - b[i]));
    if (!std::isfinite(res) || !(maxErr < (test.m == 2 ? .03 : .001)) ||
        (n == 0) != test.solved || n > test.m) throw std::runtime_error("FGMRES result");
    std::cout << test.m << " identity=" << test.identity << " steps=" << n
              << " residual=" << res << " max error=" << maxErr << std::endl;
    out.write(reinterpret_cast<const char*>(&x[0]), sizeof(double)*x.GetLocSize());
  }
  out.close();
}
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  SU2_MPI::Init(&argc, &argv);
  check(argv[1]);
  SU2_MPI::Finalize();
}

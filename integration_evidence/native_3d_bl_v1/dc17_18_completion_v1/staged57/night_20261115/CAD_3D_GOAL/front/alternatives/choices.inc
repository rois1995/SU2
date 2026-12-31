  // Distinct and overlapping supports, including two fixed cells.
  for (size_t trial = 0; trial < 300; ++trial) {
    std::array<Id, 8> ids{0,1,2,3,4,5,6,7};
    std::array<MotionChoices, 2> rows;
    for (auto& row : rows) {
      std::shuffle(ids.begin(), ids.end(), generator);
      const unsigned truth = generator() & 65535;
      row = MotionChoices::Build(std::array<Id,4>{ids[0], ids[1], ids[2], ids[3]},
                                 trial == 1 ? 0u : (generator() & 15u), [=](unsigned i){ return truth & (1u << i); });
    }
    const auto both = MotionChoices::Either(rows[0],rows[1]);
    for (unsigned i = 0; i < 256; ++i) {
      Held h;
      for (unsigned j = 0; j < 8; ++j) if (i & (1u << j)) h.insert(j);
      assert(both.valid[both.Mask(h)] == (rows[0].valid[rows[0].Mask(h)] || rows[1].valid[rows[1].Mask(h)]));
    }
  }
  std::array<Id,4> a{10,11,12,13}, b{14,15,16,17};
  const auto full = [](unsigned m){return m == 15;};
  const auto choice = MotionChoices::Either(MotionChoices::Build(a,15,full), MotionChoices::Build(b,15,full));
  Held actual;
  assert(choice.count == 8 && choice.valid[255] && MotionSearch::Solve({choice}, {10}, actual));
  assert(actual == Held(b.begin(), b.end()));
  // A connected chain with more forced choices than the search budget.
  std::vector<MotionChoices> chain;
  for (Id i = 0; i <= PatchOptimizerWork; ++i)
    chain.push_back(MotionChoices::Build(std::array<Id,3>{i,i+1,i+2},3,[=](unsigned m){
      return i == 0 ? m == 3 : m != 1;
    }));
  assert(MotionSearch::Solve(chain, {}, actual) && actual.size() == PatchOptimizerWork + 2);
  for (const auto& row : chain) assert(row.valid[row.Mask(actual)]);
  std::cout << "300 paired truth tables, 8 independent bits and a connected chain of " << actual.size() << " holds" << std::endl;

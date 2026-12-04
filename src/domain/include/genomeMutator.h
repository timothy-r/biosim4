#pragma once

namespace BS {

class Genome;
struct RandomUintGenerator;

class GenomeMutator {
public:
    struct Settings {
        unsigned maxGenomeLength;
        double pointMutationRate;
        double insertionDeletionRate;
        double deletionRatio;
    };

    GenomeMutator(RandomUintGenerator &generator, const Settings &settings);

    // Applies at most one insertion or deletion, then attempts point mutations.
    void mutate(Genome &genome) const;

private:
    void mutateLength(Genome &genome) const;
    void flipRandomBit(Genome &genome) const;

    RandomUintGenerator &generator;
    Settings settings;
};

} // namespace BS

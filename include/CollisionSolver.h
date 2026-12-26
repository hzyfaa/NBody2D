#ifndef COLLISION_SOLVER_H
#define COLLISION_SOLVER_H

#include "Body.h"
#include "WorkPartition.h"

#include <vector>

// Separates overlapping bodies and applies contact impulses.
// Returns whether any body moved.
bool resolveContacts(std::vector<Body> &bodies, float correction,
                     float restitution, const WorkExecutor &executor);

#endif

#pragma once
#include <QStringList>

namespace podlord {
inline const QStringList resourceProblemCodes{"CrashLoopBackOff", "ImagePullBackOff", "ErrImagePull", "InvalidImageName",
    "CreateContainerConfigError", "CreateContainerError", "OOMKilled", "Evicted", "Unschedulable",
    "ProgressDeadlineExceeded", "NotReady"};
}

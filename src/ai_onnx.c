/* Optional ONNX Runtime backend for sort-choice prediction.
 * Compiled only with -DLISTS_WITH_ONNX=ON and ONNX Runtime present.
 * Model contract: input float[4] features, output float[4] scores for
 * [insertion, merge, natural, radix]; argmax wins. Any failure returns
 * false and the caller falls back to the lightweight C model. */
#include "lists_ai.h"
#include <onnxruntime_c_api.h>
#include <stdlib.h>
#include <string.h>
bool lists_ai_onnx_choose(const char *model_path, const float features[4],
                          lists_sort_kind_t *out) {
  if (!model_path || !features || !out) return false;
  const OrtApi *api = OrtGetApiBase()->GetApi(ORT_API_VERSION);
  OrtEnv *env = NULL; OrtSession *session = NULL;
  OrtSessionOptions *opts = NULL; OrtMemoryInfo *mem = NULL;
  OrtValue *input = NULL, *output = NULL;
  bool ok = false;
  if (api->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "lists", &env)) goto done;
  if (api->CreateSessionOptions(&opts)) goto done;
  if (api->CreateSession(env, model_path, opts, &session)) goto done;
  if (api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mem))
    goto done;
  int64_t shape[2] = {1, 4};
  if (api->CreateTensorWithDataAsOrtValue(
          mem, (void *)features, 4 * sizeof(float), shape, 2,
          ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &input)) goto done;
  const char *in_names[] = {"features"};
  const char *out_names[] = {"scores"};
  if (api->Run(session, NULL, in_names, (const OrtValue *const *)&input, 1,
               out_names, 1, &output)) goto done;
  float *scores = NULL;
  if (api->GetTensorMutableData(output, (void **)&scores)) goto done;
  int best = 0;
  for (int i = 1; i < 4; i++) if (scores[i] > scores[best]) best = i;
  *out = (lists_sort_kind_t)best;
  ok = true;
done:
  if (output) api->ReleaseValue(output);
  if (input) api->ReleaseValue(input);
  if (mem) api->ReleaseMemoryInfo(mem);
  if (session) api->ReleaseSession(session);
  if (opts) api->ReleaseSessionOptions(opts);
  if (env) api->ReleaseEnv(env);
  return ok;
}

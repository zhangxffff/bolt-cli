/*
 * Copyright (c) Facebook, Inc. and its affiliates.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * --------------------------------------------------------------------------
 * Copyright (c) ByteDance Ltd. and/or its affiliates.
 * SPDX-License-Identifier: Apache-2.0
 *
 * This file has been modified by ByteDance Ltd. and/or its affiliates on
 * 2026-03-25.
 *
 * Original file was released under the Apache License 2.0,
 * with the full license text available at:
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * This modified file is released under the same license.
 * --------------------------------------------------------------------------
 */

#include "substrait_rewrite/PlanRewriter.h"

#include "bolt/common/encode/Base64.h"
#include "bolt/substrait/proto/substrait/plan.pb.h"

#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace {

constexpr char kCountStarPlanBase64[] =
    "EhUaEwj/////DxoFY291bnQg/////w8aXhJcClA6TgoFEgMKAQESOyI5Eic6JQoCEgASHwodEhMKB2NvbHVtbjESCAoEOgIQARgCKgYKBAoCOAEaACIMCgowAToGGgQKAjgBGggSBgoCEgAiABIIY291bnQoKikyDhBNKgpkYXRhZnVzaW9u";

constexpr char kGroupedCountPlanBase64[] =
    "EhUaEwj/////DxoFY291bnQg/////w8amwESmAEKiAE6hQEKBhIECgICAxJlImMSOjo4CgUSAwoBARIlCiMSEwoHY29sdW1uMRIICgQ6AhABGAIqDAoECgI4AQoECgI4AhoIEgYKAhIAIgAaDQoIEgYKAhIAIgASAQAiDAoKMAE6BhoECgI4ASoIEgYKAhIAIgAaCBIGCgISACIAGgoSCAoEEgIIASIAEgF4Eghjb3VudCgqKTIOEE0qCmRhdGFmdXNpb24=";

constexpr char kSumCountAvgPlanBase64[] =
    "EhMaEQj/////DxoDc3VtIP////8PEhcaFQj/////DxABGgVjb3VudCD/////DxIVGhMI/////w8QAhoDYXZnIP////8PGoQSEoESCsIROr8RCgcSBQoDAwQFEpERIo4RErkQCrYQEpsQCgdXYXRjaElECgpKYXZhRW5hYmxlCgVUaXRsZQoJR29vZEV2ZW50CglFdmVudFRpbWUKCUV2ZW50RGF0ZQoJQ291bnRlcklECghDbGllbnRJUAoIUmVnaW9uSUQKBlVzZXJJRAoMQ291bnRlckNsYXNzCgJPUwoJVXNlckFnZW50CgNVUkwKB1JlZmVyZXIKCUlzUmVmcmVzaAoRUmVmZXJlckNhdGVnb3J5SUQKD1JlZmVyZXJSZWdpb25JRAoNVVJMQ2F0ZWdvcnlJRAoLVVJMUmVnaW9uSUQKD1Jlc29sdXRpb25XaWR0aAoQUmVzb2x1dGlvbkhlaWdodAoPUmVzb2x1dGlvbkRlcHRoCgpGbGFzaE1ham9yCgpGbGFzaE1pbm9yCgtGbGFzaE1pbm9yMgoITmV0TWFqb3IKCE5ldE1pbm9yCg5Vc2VyQWdlbnRNYWpvcgoOVXNlckFnZW50TWlub3IKDENvb2tpZUVuYWJsZQoQSmF2YXNjcmlwdEVuYWJsZQoISXNNb2JpbGUKC01vYmlsZVBob25lChBNb2JpbGVQaG9uZU1vZGVsCgZQYXJhbXMKC0lQTmV0d29ya0lECg5UcmFmaWNTb3VyY2VJRAoOU2VhcmNoRW5naW5lSUQKDFNlYXJjaFBocmFzZQoLQWR2RW5naW5lSUQKC0lzQXJ0aWZpY2FsChFXaW5kb3dDbGllbnRXaWR0aAoSV2luZG93Q2xpZW50SGVpZ2h0Cg5DbGllbnRUaW1lWm9uZQoPQ2xpZW50RXZlbnRUaW1lChNTaWx2ZXJsaWdodFZlcnNpb24xChNTaWx2ZXJsaWdodFZlcnNpb24yChNTaWx2ZXJsaWdodFZlcnNpb24zChNTaWx2ZXJsaWdodFZlcnNpb240CgtQYWdlQ2hhcnNldAoLQ29kZVZlcnNpb24KBklzTGluawoKSXNEb3dubG9hZAoLSXNOb3RCb3VuY2UKB0ZVbmlxSUQKC09yaWdpbmFsVVJMCgNISUQKDElzT2xkQ291bnRlcgoHSXNFdmVudAoLSXNQYXJhbWV0ZXIKDURvbnRDb3VudEhpdHMKCFdpdGhIYXNoCghIaXRDb2xvcgoOTG9jYWxFdmVudFRpbWUKA0FnZQoDU2V4CgZJbmNvbWUKCUludGVyZXN0cwoJUm9ib3RuZXNzCghSZW1vdGVJUAoKV2luZG93TmFtZQoKT3BlbmVyTmFtZQoNSGlzdG9yeUxlbmd0aAoPQnJvd3Nlckxhbmd1YWdlCg5Ccm93c2VyQ291bnRyeQoNU29jaWFsTmV0d29yawoMU29jaWFsQWN0aW9uCglIVFRQRXJyb3IKClNlbmRUaW1pbmcKCUROU1RpbWluZwoNQ29ubmVjdFRpbWluZwoTUmVzcG9uc2VTdGFydFRpbWluZwoRUmVzcG9uc2VFbmRUaW1pbmcKC0ZldGNoVGltaW5nChVTb2NpYWxTb3VyY2VOZXR3b3JrSUQKEFNvY2lhbFNvdXJjZVBhZ2UKClBhcmFtUHJpY2UKDFBhcmFtT3JkZXJJRAoNUGFyYW1DdXJyZW5jeQoPUGFyYW1DdXJyZW5jeUlEChNPcGVuc3RhdFNlcnZpY2VOYW1lChJPcGVuc3RhdENhbXBhaWduSUQKDE9wZW5zdGF0QWRJRAoQT3BlbnN0YXRTb3VyY2VJRAoJVVRNU291cmNlCglVVE1NZWRpdW0KC1VUTUNhbXBhaWduCgpVVE1Db250ZW50CgdVVE1UZXJtCgdGcm9tVGFnCghIYXNHQ0xJRAoLUmVmZXJlckhhc2gKB1VSTEhhc2gKBENMSUQSsgUKBDoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEOgIQAgoGGgQIARACCgQqAhACCgQqAhACCgQqAhACCgQ6AhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEOgIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgQ6AhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQ6AhACCgQ6AhACCgQqAhACGAIiCgoICgIIFAoCCCg6CgoIaGl0c19yYXcaACIeChwwAToYGhZaFAoEOgIQARIKEggKBBICCAEiABgCIg4KDAgBMAE6BhoECgI4ASIeChwIAjABOhYaFFoSCgRaAhABEggSBgoCEgAiABgCGggSBgoCEgAiABoKEggKBBICCAEiABoKEggKBBICCAIiABIVc3VtKGhpdHMuQWR2RW5naW5lSUQpEghjb3VudCgqKRIZYXZnKGhpdHMuUmVzb2x1dGlvbldpZHRoKTIOEE0qCmRhdGFmdXNpb24=";

constexpr char kDistinctCountPlanBase64[] =
    "EhUaEwj/////DxoFY291bnQg/////w8aqBESpREKhRE6ghEKBRIDCgEBEu4QIusQEtQQItEQErUQCrIQEpsQCgdXYXRjaElECgpKYXZhRW5hYmxlCgVUaXRsZQoJR29vZEV2ZW50CglFdmVudFRpbWUKCUV2ZW50RGF0ZQoJQ291bnRlcklECghDbGllbnRJUAoIUmVnaW9uSUQKBlVzZXJJRAoMQ291bnRlckNsYXNzCgJPUwoJVXNlckFnZW50CgNVUkwKB1JlZmVyZXIKCUlzUmVmcmVzaAoRUmVmZXJlckNhdGVnb3J5SUQKD1JlZmVyZXJSZWdpb25JRAoNVVJMQ2F0ZWdvcnlJRAoLVVJMUmVnaW9uSUQKD1Jlc29sdXRpb25XaWR0aAoQUmVzb2x1dGlvbkhlaWdodAoPUmVzb2x1dGlvbkRlcHRoCgpGbGFzaE1ham9yCgpGbGFzaE1pbm9yCgtGbGFzaE1pbm9yMgoITmV0TWFqb3IKCE5ldE1pbm9yCg5Vc2VyQWdlbnRNYWpvcgoOVXNlckFnZW50TWlub3IKDENvb2tpZUVuYWJsZQoQSmF2YXNjcmlwdEVuYWJsZQoISXNNb2JpbGUKC01vYmlsZVBob25lChBNb2JpbGVQaG9uZU1vZGVsCgZQYXJhbXMKC0lQTmV0d29ya0lECg5UcmFmaWNTb3VyY2VJRAoOU2VhcmNoRW5naW5lSUQKDFNlYXJjaFBocmFzZQoLQWR2RW5naW5lSUQKC0lzQXJ0aWZpY2FsChFXaW5kb3dDbGllbnRXaWR0aAoSV2luZG93Q2xpZW50SGVpZ2h0Cg5DbGllbnRUaW1lWm9uZQoPQ2xpZW50RXZlbnRUaW1lChNTaWx2ZXJsaWdodFZlcnNpb24xChNTaWx2ZXJsaWdodFZlcnNpb24yChNTaWx2ZXJsaWdodFZlcnNpb24zChNTaWx2ZXJsaWdodFZlcnNpb240CgtQYWdlQ2hhcnNldAoLQ29kZVZlcnNpb24KBklzTGluawoKSXNEb3dubG9hZAoLSXNOb3RCb3VuY2UKB0ZVbmlxSUQKC09yaWdpbmFsVVJMCgNISUQKDElzT2xkQ291bnRlcgoHSXNFdmVudAoLSXNQYXJhbWV0ZXIKDURvbnRDb3VudEhpdHMKCFdpdGhIYXNoCghIaXRDb2xvcgoOTG9jYWxFdmVudFRpbWUKA0FnZQoDU2V4CgZJbmNvbWUKCUludGVyZXN0cwoJUm9ib3RuZXNzCghSZW1vdGVJUAoKV2luZG93TmFtZQoKT3BlbmVyTmFtZQoNSGlzdG9yeUxlbmd0aAoPQnJvd3Nlckxhbmd1YWdlCg5Ccm93c2VyQ291bnRyeQoNU29jaWFsTmV0d29yawoMU29jaWFsQWN0aW9uCglIVFRQRXJyb3IKClNlbmRUaW1pbmcKCUROU1RpbWluZwoNQ29ubmVjdFRpbWluZwoTUmVzcG9uc2VTdGFydFRpbWluZwoRUmVzcG9uc2VFbmRUaW1pbmcKC0ZldGNoVGltaW5nChVTb2NpYWxTb3VyY2VOZXR3b3JrSUQKEFNvY2lhbFNvdXJjZVBhZ2UKClBhcmFtUHJpY2UKDFBhcmFtT3JkZXJJRAoNUGFyYW1DdXJyZW5jeQoPUGFyYW1DdXJyZW5jeUlEChNPcGVuc3RhdFNlcnZpY2VOYW1lChJPcGVuc3RhdENhbXBhaWduSUQKDE9wZW5zdGF0QWRJRAoQT3BlbnN0YXRTb3VyY2VJRAoJVVRNU291cmNlCglVVE1NZWRpdW0KC1VUTUNhbXBhaWduCgpVVE1Db250ZW50CgdVVE1UZXJtCgdGcm9tVGFnCghIYXNHQ0xJRAoLUmVmZXJlckhhc2gKB1VSTEhhc2gKBENMSUQSsgUKBDoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEOgIQAgoGGgQIARACCgQqAhACCgQqAhACCgQqAhACCgQ6AhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEOgIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgQ6AhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQ6AhACCgQ6AhACCgQqAhACGAIiBgoECgIICToKCghoaXRzX3JhdxoNCggSBgoCEgAiABIBACoIEgYKAhIAIgAaACIQCg4wAToKGggSBgoCEgAiABoIEgYKAhIAIgASG2NvdW50KERJU1RJTkNUIGhpdHMuVXNlcklEKTIOEE0qCmRhdGFmdXNpb24=";

constexpr char kMinMaxPlanBase64[] =
    "EhMaEQj/////DxoDbWluIP////8PEhUaEwj/////DxABGgNtYXgg/////w8awxESwBEKkxEikBES5RA64hAKBRIDCgEBErUQCrIQEpsQCgdXYXRjaElECgpKYXZhRW5hYmxlCgVUaXRsZQoJR29vZEV2ZW50CglFdmVudFRpbWUKCUV2ZW50RGF0ZQoJQ291bnRlcklECghDbGllbnRJUAoIUmVnaW9uSUQKBlVzZXJJRAoMQ291bnRlckNsYXNzCgJPUwoJVXNlckFnZW50CgNVUkwKB1JlZmVyZXIKCUlzUmVmcmVzaAoRUmVmZXJlckNhdGVnb3J5SUQKD1JlZmVyZXJSZWdpb25JRAoNVVJMQ2F0ZWdvcnlJRAoLVVJMUmVnaW9uSUQKD1Jlc29sdXRpb25XaWR0aAoQUmVzb2x1dGlvbkhlaWdodAoPUmVzb2x1dGlvbkRlcHRoCgpGbGFzaE1ham9yCgpGbGFzaE1pbm9yCgtGbGFzaE1pbm9yMgoITmV0TWFqb3IKCE5ldE1pbm9yCg5Vc2VyQWdlbnRNYWpvcgoOVXNlckFnZW50TWlub3IKDENvb2tpZUVuYWJsZQoQSmF2YXNjcmlwdEVuYWJsZQoISXNNb2JpbGUKC01vYmlsZVBob25lChBNb2JpbGVQaG9uZU1vZGVsCgZQYXJhbXMKC0lQTmV0d29ya0lECg5UcmFmaWNTb3VyY2VJRAoOU2VhcmNoRW5naW5lSUQKDFNlYXJjaFBocmFzZQoLQWR2RW5naW5lSUQKC0lzQXJ0aWZpY2FsChFXaW5kb3dDbGllbnRXaWR0aAoSV2luZG93Q2xpZW50SGVpZ2h0Cg5DbGllbnRUaW1lWm9uZQoPQ2xpZW50RXZlbnRUaW1lChNTaWx2ZXJsaWdodFZlcnNpb24xChNTaWx2ZXJsaWdodFZlcnNpb24yChNTaWx2ZXJsaWdodFZlcnNpb24zChNTaWx2ZXJsaWdodFZlcnNpb240CgtQYWdlQ2hhcnNldAoLQ29kZVZlcnNpb24KBklzTGluawoKSXNEb3dubG9hZAoLSXNOb3RCb3VuY2UKB0ZVbmlxSUQKC09yaWdpbmFsVVJMCgNISUQKDElzT2xkQ291bnRlcgoHSXNFdmVudAoLSXNQYXJhbWV0ZXIKDURvbnRDb3VudEhpdHMKCFdpdGhIYXNoCghIaXRDb2xvcgoOTG9jYWxFdmVudFRpbWUKA0FnZQoDU2V4CgZJbmNvbWUKCUludGVyZXN0cwoJUm9ib3RuZXNzCghSZW1vdGVJUAoKV2luZG93TmFtZQoKT3BlbmVyTmFtZQoNSGlzdG9yeUxlbmd0aAoPQnJvd3Nlckxhbmd1YWdlCg5Ccm93c2VyQ291bnRyeQoNU29jaWFsTmV0d29yawoMU29jaWFsQWN0aW9uCglIVFRQRXJyb3IKClNlbmRUaW1pbmcKCUROU1RpbWluZwoNQ29ubmVjdFRpbWluZwoTUmVzcG9uc2VTdGFydFRpbWluZwoRUmVzcG9uc2VFbmRUaW1pbmcKC0ZldGNoVGltaW5nChVTb2NpYWxTb3VyY2VOZXR3b3JrSUQKEFNvY2lhbFNvdXJjZVBhZ2UKClBhcmFtUHJpY2UKDFBhcmFtT3JkZXJJRAoNUGFyYW1DdXJyZW5jeQoPUGFyYW1DdXJyZW5jeUlEChNPcGVuc3RhdFNlcnZpY2VOYW1lChJPcGVuc3RhdENhbXBhaWduSUQKDE9wZW5zdGF0QWRJRAoQT3BlbnN0YXRTb3VyY2VJRAoJVVRNU291cmNlCglVVE1NZWRpdW0KC1VUTUNhbXBhaWduCgpVVE1Db250ZW50CgdVVE1UZXJtCgdGcm9tVGFnCghIYXNHQ0xJRAoLUmVmZXJlckhhc2gKB1VSTEhhc2gKBENMSUQSsgUKBDoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEOgIQAgoGGgQIARACCgQqAhACCgQqAhACCgQqAhACCgQ6AhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEOgIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgQ6AhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQ6AhACCgQ6AhACCgQqAhACGAIiBgoECgIIBToKCghoaXRzX3JhdxohWh8KBYIBAhABEhRaEgoEKgIQARIIEgYKAhIAIgAYAhgCGgAiEAoOMAE6ChoIEgYKAhIAIgAiEgoQCAEwAToKGggSBgoCEgAiABITbWluKGhpdHMuRXZlbnREYXRlKRITbWF4KGhpdHMuRXZlbnREYXRlKTIOEE0qCmRhdGFmdXNpb24=";

constexpr char kExtractGroupingPlanBase64[] =
    "EiQaIgj/////DxoUdG9fdGltZXN0YW1wX3NlY29uZHMg/////w8SFxoVCP////8PEAIaBWNvdW50IP////8PEhsaGQj/////DxABGglkYXRlX3BhcnQg/////w8aphMSoxMK/RI6+hIKCBIGCgQFBgcIEr8SGrwSErMSKrASEp0SOpoSCgkSBwoFBAUGBwgS0hEizxESuRAKthASmxAKB1dhdGNoSUQKCkphdmFFbmFibGUKBVRpdGxlCglHb29kRXZlbnQKCUV2ZW50VGltZQoJRXZlbnREYXRlCglDb3VudGVySUQKCENsaWVudElQCghSZWdpb25JRAoGVXNlcklECgxDb3VudGVyQ2xhc3MKAk9TCglVc2VyQWdlbnQKA1VSTAoHUmVmZXJlcgoJSXNSZWZyZXNoChFSZWZlcmVyQ2F0ZWdvcnlJRAoPUmVmZXJlclJlZ2lvbklECg1VUkxDYXRlZ29yeUlECgtVUkxSZWdpb25JRAoPUmVzb2x1dGlvbldpZHRoChBSZXNvbHV0aW9uSGVpZ2h0Cg9SZXNvbHV0aW9uRGVwdGgKCkZsYXNoTWFqb3IKCkZsYXNoTWlub3IKC0ZsYXNoTWlub3IyCghOZXRNYWpvcgoITmV0TWlub3IKDlVzZXJBZ2VudE1ham9yCg5Vc2VyQWdlbnRNaW5vcgoMQ29va2llRW5hYmxlChBKYXZhc2NyaXB0RW5hYmxlCghJc01vYmlsZQoLTW9iaWxlUGhvbmUKEE1vYmlsZVBob25lTW9kZWwKBlBhcmFtcwoLSVBOZXR3b3JrSUQKDlRyYWZpY1NvdXJjZUlECg5TZWFyY2hFbmdpbmVJRAoMU2VhcmNoUGhyYXNlCgtBZHZFbmdpbmVJRAoLSXNBcnRpZmljYWwKEVdpbmRvd0NsaWVudFdpZHRoChJXaW5kb3dDbGllbnRIZWlnaHQKDkNsaWVudFRpbWVab25lCg9DbGllbnRFdmVudFRpbWUKE1NpbHZlcmxpZ2h0VmVyc2lvbjEKE1NpbHZlcmxpZ2h0VmVyc2lvbjIKE1NpbHZlcmxpZ2h0VmVyc2lvbjMKE1NpbHZlcmxpZ2h0VmVyc2lvbjQKC1BhZ2VDaGFyc2V0CgtDb2RlVmVyc2lvbgoGSXNMaW5rCgpJc0Rvd25sb2FkCgtJc05vdEJvdW5jZQoHRlVuaXFJRAoLT3JpZ2luYWxVUkwKA0hJRAoMSXNPbGRDb3VudGVyCgdJc0V2ZW50CgtJc1BhcmFtZXRlcgoNRG9udENvdW50SGl0cwoIV2l0aEhhc2gKCEhpdENvbG9yCg5Mb2NhbEV2ZW50VGltZQoDQWdlCgNTZXgKBkluY29tZQoJSW50ZXJlc3RzCglSb2JvdG5lc3MKCFJlbW90ZUlQCgpXaW5kb3dOYW1lCgpPcGVuZXJOYW1lCg1IaXN0b3J5TGVuZ3RoCg9Ccm93c2VyTGFuZ3VhZ2UKDkJyb3dzZXJDb3VudHJ5Cg1Tb2NpYWxOZXR3b3JrCgxTb2NpYWxBY3Rpb24KCUhUVFBFcnJvcgoKU2VuZFRpbWluZwoJRE5TVGltaW5nCg1Db25uZWN0VGltaW5nChNSZXNwb25zZVN0YXJ0VGltaW5nChFSZXNwb25zZUVuZFRpbWluZwoLRmV0Y2hUaW1pbmcKFVNvY2lhbFNvdXJjZU5ldHdvcmtJRAoQU29jaWFsU291cmNlUGFnZQoKUGFyYW1QcmljZQoMUGFyYW1PcmRlcklECg1QYXJhbUN1cnJlbmN5Cg9QYXJhbUN1cnJlbmN5SUQKE09wZW5zdGF0U2VydmljZU5hbWUKEk9wZW5zdGF0Q2FtcGFpZ25JRAoMT3BlbnN0YXRBZElEChBPcGVuc3RhdFNvdXJjZUlECglVVE1Tb3VyY2UKCVVUTU1lZGl1bQoLVVRNQ2FtcGFpZ24KClVUTUNvbnRlbnQKB1VUTVRlcm0KB0Zyb21UYWcKCEhhc0dDTElECgtSZWZlcmVySGFzaAoHVVJMSGFzaAoEQ0xJRBKyBQoEOgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQ6AhACCgYaBAgBEAIKBCoCEAIKBCoCEAIKBCoCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQqAhACCgQaAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQ6AhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQaAhACCgZiBAgCEAIKBDoCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBBoCEAIKBDoCEAIKBDoCEAIKBCoCEAIYAiIOCgwKAggECgIICQoCCCc6BgoEaGl0cxpDCgoSCAoEEgIIASIACiQaIggBIgwaCgoIYgZNSU5VVEUiEBoOGgwiChoIEgYKAhIAIgAKChIICgQSAggCIgASAwABAiIOCgwIAjABOgYaBAoCOAEqChIICgQSAggBIgAqJBoiCAEiDBoKCghiBk1JTlVURSIQGg4aDCIKGggSBgoCEgAiACoKEggKBBICCAIiABoIEgYKAhIAIgAaChIICgQSAggBIgAaChIICgQSAggCIgAaChIICgQSAggDIgAaChIICgQSAggDIgAaDgoKEggKBBICCAQiABADMgQKAjgKGggSBgoCEgAiABoKEggKBBICCAEiABoKEggKBBICCAIiABoKEggKBBICCAMiABIGVXNlcklEEgFtEgxTZWFyY2hQaHJhc2USCGNvdW50KCopMg4QTSoKZGF0YWZ1c2lvbg==";

constexpr char kArithmeticGroupingPlanBase64[] =
    "EhgaFgj/////DxoIc3VidHJhY3Qg/////w8SFxoVCP////8PEAEaBWNvdW50IP////8PGvMTEvATCpITGo8TEoYTKoMTEvASOu0SCgkSBwoFBQYHCAkSpRIiohIS3xA63BAKBhIECgIBAhKxEAquEBKbEAoHV2F0Y2hJRAoKSmF2YUVuYWJsZQoFVGl0bGUKCUdvb2RFdmVudAoJRXZlbnRUaW1lCglFdmVudERhdGUKCUNvdW50ZXJJRAoIQ2xpZW50SVAKCFJlZ2lvbklECgZVc2VySUQKDENvdW50ZXJDbGFzcwoCT1MKCVVzZXJBZ2VudAoDVVJMCgdSZWZlcmVyCglJc1JlZnJlc2gKEVJlZmVyZXJDYXRlZ29yeUlECg9SZWZlcmVyUmVnaW9uSUQKDVVSTENhdGVnb3J5SUQKC1VSTFJlZ2lvbklECg9SZXNvbHV0aW9uV2lkdGgKEFJlc29sdXRpb25IZWlnaHQKD1Jlc29sdXRpb25EZXB0aAoKRmxhc2hNYWpvcgoKRmxhc2hNaW5vcgoLRmxhc2hNaW5vcjIKCE5ldE1ham9yCghOZXRNaW5vcgoOVXNlckFnZW50TWFqb3IKDlVzZXJBZ2VudE1pbm9yCgxDb29raWVFbmFibGUKEEphdmFzY3JpcHRFbmFibGUKCElzTW9iaWxlCgtNb2JpbGVQaG9uZQoQTW9iaWxlUGhvbmVNb2RlbAoGUGFyYW1zCgtJUE5ldHdvcmtJRAoOVHJhZmljU291cmNlSUQKDlNlYXJjaEVuZ2luZUlECgxTZWFyY2hQaHJhc2UKC0FkdkVuZ2luZUlECgtJc0FydGlmaWNhbAoRV2luZG93Q2xpZW50V2lkdGgKEldpbmRvd0NsaWVudEhlaWdodAoOQ2xpZW50VGltZVpvbmUKD0NsaWVudEV2ZW50VGltZQoTU2lsdmVybGlnaHRWZXJzaW9uMQoTU2lsdmVybGlnaHRWZXJzaW9uMgoTU2lsdmVybGlnaHRWZXJzaW9uMwoTU2lsdmVybGlnaHRWZXJzaW9uNAoLUGFnZUNoYXJzZXQKC0NvZGVWZXJzaW9uCgZJc0xpbmsKCklzRG93bmxvYWQKC0lzTm90Qm91bmNlCgdGVW5pcUlECgtPcmlnaW5hbFVSTAoDSElECgxJc09sZENvdW50ZXIKB0lzRXZlbnQKC0lzUGFyYW1ldGVyCg1Eb250Q291bnRIaXRzCghXaXRoSGFzaAoISGl0Q29sb3IKDkxvY2FsRXZlbnRUaW1lCgNBZ2UKA1NleAoGSW5jb21lCglJbnRlcmVzdHMKCVJvYm90bmVzcwoIUmVtb3RlSVAKCldpbmRvd05hbWUKCk9wZW5lck5hbWUKDUhpc3RvcnlMZW5ndGgKD0Jyb3dzZXJMYW5ndWFnZQoOQnJvd3NlckNvdW50cnkKDVNvY2lhbE5ldHdvcmsKDFNvY2lhbEFjdGlvbgoJSFRUUEVycm9yCgpTZW5kVGltaW5nCglETlNUaW1pbmcKDUNvbm5lY3RUaW1pbmcKE1Jlc3BvbnNlU3RhcnRUaW1pbmcKEVJlc3BvbnNlRW5kVGltaW5nCgtGZXRjaFRpbWluZwoVU29jaWFsU291cmNlTmV0d29ya0lEChBTb2NpYWxTb3VyY2VQYWdlCgpQYXJhbVByaWNlCgxQYXJhbU9yZGVySUQKDVBhcmFtQ3VycmVuY3kKD1BhcmFtQ3VycmVuY3lJRAoTT3BlbnN0YXRTZXJ2aWNlTmFtZQoST3BlbnN0YXRDYW1wYWlnbklECgxPcGVuc3RhdEFkSUQKEE9wZW5zdGF0U291cmNlSUQKCVVUTVNvdXJjZQoJVVRNTWVkaXVtCgtVVE1DYW1wYWlnbgoKVVRNQ29udGVudAoHVVRNVGVybQoHRnJvbVRhZwoISGFzR0NMSUQKC1JlZmVyZXJIYXNoCgdVUkxIYXNoCgRDTElEErIFCgQ6AhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBDoCEAIKBhoECAEQAgoEKgIQAgoEKgIQAgoEKgIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBCoCEAIKBBoCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoEKgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQ6AhACCgQaAhACCgQaAhACCgQqAhACCgQaAhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBDoCEAIKBmIECAIQAgoEKgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgQ6AhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQqAhACCgQqAhACCgQqAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBBoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBCoCEAIKBBoCEAIKBmIECAIQAgoEOgIQAgoGYgQIAhACCgZiBAgCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoEGgIQAgoEOgIQAgoEOgIQAgoEKgIQAhgCIgYKBAoCCAc6BgoEaGl0cxoUWhIKBDoCEAESCBIGCgISACIAGAIaCBIGCgISACIAGloKChIICgQSAggBIgAKFhoUIgoaCBIGCgISACIAIgYaBAoCOAEKFhoUIgoaCBIGCgISACIAIgYaBAoCOAIKFhoUIgoaCBIGCgISACIAIgYaBAoCOAMSBAABAgMiDgoMCAEwAToGGgQKAjgBKgoSCAoEEgIIASIAKhYaFCIKGggSBgoCEgAiACIGGgQKAjgBKhYaFCIKGggSBgoCEgAiACIGGgQKAjgCKhYaFCIKGggSBgoCEgAiACIGGgQKAjgDGggSBgoCEgAiABoKEggKBBICCAEiABoKEggKBBICCAIiABoKEggKBBICCAMiABoKEggKBBICCAQiABoOCgoSCAoEEgIIBCIAEAMyBAoCOAoSCENsaWVudElQEhhoaXRzLkNsaWVudElQIC0gSW50NjQoMSkSGGhpdHMuQ2xpZW50SVAgLSBJbnQ2NCgyKRIYaGl0cy5DbGllbnRJUCAtIEludDY0KDMpEgFjMg4QTSoKZGF0YWZ1c2lvbg==";

constexpr char kClickBenchQ9PlanBase64[] =
    "EhMaEQj/////DxoDc3VtIP////8PEhUaEwj/////DxACGgNhdmcg/////w8SFxoVCP////8PEAEaBWNvdW50IP////8PGpMTEpATCrESGq4SEqUSKqISEo8SOowSCgkSBwoFBQYHCAkSxBEiwRESvRAKuhASmxAKB1dhdGNoSUQKCkphdmFFbmFibGUKBVRpdGxlCglHb29kRXZlbnQKCUV2ZW50VGltZQoJRXZlbnREYXRlCglDb3VudGVySUQKCENsaWVudElQCghSZWdpb25JRAoGVXNlcklECgxDb3VudGVyQ2xhc3MKAk9TCglVc2VyQWdlbnQKA1VSTAoHUmVmZXJlcgoJSXNSZWZyZXNoChFSZWZlcmVyQ2F0ZWdvcnlJRAoPUmVmZXJlclJlZ2lvbklECg1VUkxDYXRlZ29yeUlECgtVUkxSZWdpb25JRAoPUmVzb2x1dGlvbldpZHRoChBSZXNvbHV0aW9uSGVpZ2h0Cg9SZXNvbHV0aW9uRGVwdGgKCkZsYXNoTWFqb3IKCkZsYXNoTWlub3IKC0ZsYXNoTWlub3IyCghOZXRNYWpvcgoITmV0TWlub3IKDlVzZXJBZ2VudE1ham9yCg5Vc2VyQWdlbnRNaW5vcgoMQ29va2llRW5hYmxlChBKYXZhc2NyaXB0RW5hYmxlCghJc01vYmlsZQoLTW9iaWxlUGhvbmUKEE1vYmlsZVBob25lTW9kZWwKBlBhcmFtcwoLSVBOZXR3b3JrSUQKDlRyYWZpY1NvdXJjZUlECg5TZWFyY2hFbmdpbmVJRAoMU2VhcmNoUGhyYXNlCgtBZHZFbmdpbmVJRAoLSXNBcnRpZmljYWwKEVdpbmRvd0NsaWVudFdpZHRoChJXaW5kb3dDbGllbnRIZWlnaHQKDkNsaWVudFRpbWVab25lCg9DbGllbnRFdmVudFRpbWUKE1NpbHZlcmxpZ2h0VmVyc2lvbjEKE1NpbHZlcmxpZ2h0VmVyc2lvbjIKE1NpbHZlcmxpZ2h0VmVyc2lvbjMKE1NpbHZlcmxpZ2h0VmVyc2lvbjQKC1BhZ2VDaGFyc2V0CgtDb2RlVmVyc2lvbgoGSXNMaW5rCgpJc0Rvd25sb2FkCgtJc05vdEJvdW5jZQoHRlVuaXFJRAoLT3JpZ2luYWxVUkwKA0hJRAoMSXNPbGRDb3VudGVyCgdJc0V2ZW50CgtJc1BhcmFtZXRlcgoNRG9udENvdW50SGl0cwoIV2l0aEhhc2gKCEhpdENvbG9yCg5Mb2NhbEV2ZW50VGltZQoDQWdlCgNTZXgKBkluY29tZQoJSW50ZXJlc3RzCglSb2JvdG5lc3MKCFJlbW90ZUlQCgpXaW5kb3dOYW1lCgpPcGVuZXJOYW1lCg1IaXN0b3J5TGVuZ3RoCg9Ccm93c2VyTGFuZ3VhZ2UKDkJyb3dzZXJDb3VudHJ5Cg1Tb2NpYWxOZXR3b3JrCgxTb2NpYWxBY3Rpb24KCUhUVFBFcnJvcgoKU2VuZFRpbWluZwoJRE5TVGltaW5nCg1Db25uZWN0VGltaW5nChNSZXNwb25zZVN0YXJ0VGltaW5nChFSZXNwb25zZUVuZFRpbWluZwoLRmV0Y2hUaW1pbmcKFVNvY2lhbFNvdXJjZU5ldHdvcmtJRAoQU29jaWFsU291cmNlUGFnZQoKUGFyYW1QcmljZQoMUGFyYW1PcmRlcklECg1QYXJhbUN1cnJlbmN5Cg9QYXJhbUN1cnJlbmN5SUQKE09wZW5zdGF0U2VydmljZU5hbWUKEk9wZW5zdGF0Q2FtcGFpZ25JRAoMT3BlbnN0YXRBZElEChBPcGVuc3RhdFNvdXJjZUlECglVVE1Tb3VyY2UKCVVUTU1lZGl1bQoLVVRNQ2FtcGFpZ24KClVUTUNvbnRlbnQKB1VUTVRlcm0KB0Zyb21UYWcKCEhhc0dDTElECgtSZWZlcmVySGFzaAoHVVJMSGFzaAoEQ0xJRBKyBQoEOgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQ6AhACCgYaBAgBEAIKBCoCEAIKBCoCEAIKBCoCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQqAhACCgQaAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQ6AhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQaAhACCgZiBAgCEAIKBDoCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBBoCEAIKBDoCEAIKBDoCEAIKBCoCEAIYAiISChAKAggICgIICQoCCBQKAggoOgYKBGhpdHMaDQoIEgYKAhIAIgASAQAiHgocMAE6GBoWWhQKBDoCEAESChIICgQSAggDIgAYAiIOCgwIATABOgYaBAoCOAEiIAoeCAIwAToYGhZaFAoEWgIQARIKEggKBBICCAIiABgCIhQKEggBMAI6DBoKEggKBBICCAEiACoIEgYKAhIAIgAaCBIGCgISACIAGgoSCAoEEgIIASIAGgoSCAoEEgIIAiIAGgoSCAoEEgIIAyIAGgoSCAoEEgIIBCIAGg4KChIICgQSAggCIgAQAzIECgI4ChIIUmVnaW9uSUQSFXN1bShoaXRzLkFkdkVuZ2luZUlEKRIBYxIZYXZnKGhpdHMuUmVzb2x1dGlvbldpZHRoKRIbY291bnQoRElTVElOQ1QgaGl0cy5Vc2VySUQpMg4QTSoKZGF0YWZ1c2lvbg==";

constexpr char kClickBenchQ32PlanBase64[] =
    "EhUaEwj/////DxABGgNzdW0g/////w8SFRoTCP////8PEAIaA2F2ZyD/////DxIVGhMI/////w8aBWNvdW50IP////8PGv4SEvsSCrISGq8SEqYSKqMSEpASOo0SCgkSBwoFBQYHCAkSxREiwhESuxAKuBASmxAKB1dhdGNoSUQKCkphdmFFbmFibGUKBVRpdGxlCglHb29kRXZlbnQKCUV2ZW50VGltZQoJRXZlbnREYXRlCglDb3VudGVySUQKCENsaWVudElQCghSZWdpb25JRAoGVXNlcklECgxDb3VudGVyQ2xhc3MKAk9TCglVc2VyQWdlbnQKA1VSTAoHUmVmZXJlcgoJSXNSZWZyZXNoChFSZWZlcmVyQ2F0ZWdvcnlJRAoPUmVmZXJlclJlZ2lvbklECg1VUkxDYXRlZ29yeUlECgtVUkxSZWdpb25JRAoPUmVzb2x1dGlvbldpZHRoChBSZXNvbHV0aW9uSGVpZ2h0Cg9SZXNvbHV0aW9uRGVwdGgKCkZsYXNoTWFqb3IKCkZsYXNoTWlub3IKC0ZsYXNoTWlub3IyCghOZXRNYWpvcgoITmV0TWlub3IKDlVzZXJBZ2VudE1ham9yCg5Vc2VyQWdlbnRNaW5vcgoMQ29va2llRW5hYmxlChBKYXZhc2NyaXB0RW5hYmxlCghJc01vYmlsZQoLTW9iaWxlUGhvbmUKEE1vYmlsZVBob25lTW9kZWwKBlBhcmFtcwoLSVBOZXR3b3JrSUQKDlRyYWZpY1NvdXJjZUlECg5TZWFyY2hFbmdpbmVJRAoMU2VhcmNoUGhyYXNlCgtBZHZFbmdpbmVJRAoLSXNBcnRpZmljYWwKEVdpbmRvd0NsaWVudFdpZHRoChJXaW5kb3dDbGllbnRIZWlnaHQKDkNsaWVudFRpbWVab25lCg9DbGllbnRFdmVudFRpbWUKE1NpbHZlcmxpZ2h0VmVyc2lvbjEKE1NpbHZlcmxpZ2h0VmVyc2lvbjIKE1NpbHZlcmxpZ2h0VmVyc2lvbjMKE1NpbHZlcmxpZ2h0VmVyc2lvbjQKC1BhZ2VDaGFyc2V0CgtDb2RlVmVyc2lvbgoGSXNMaW5rCgpJc0Rvd25sb2FkCgtJc05vdEJvdW5jZQoHRlVuaXFJRAoLT3JpZ2luYWxVUkwKA0hJRAoMSXNPbGRDb3VudGVyCgdJc0V2ZW50CgtJc1BhcmFtZXRlcgoNRG9udENvdW50SGl0cwoIV2l0aEhhc2gKCEhpdENvbG9yCg5Mb2NhbEV2ZW50VGltZQoDQWdlCgNTZXgKBkluY29tZQoJSW50ZXJlc3RzCglSb2JvdG5lc3MKCFJlbW90ZUlQCgpXaW5kb3dOYW1lCgpPcGVuZXJOYW1lCg1IaXN0b3J5TGVuZ3RoCg9Ccm93c2VyTGFuZ3VhZ2UKDkJyb3dzZXJDb3VudHJ5Cg1Tb2NpYWxOZXR3b3JrCgxTb2NpYWxBY3Rpb24KCUhUVFBFcnJvcgoKU2VuZFRpbWluZwoJRE5TVGltaW5nCg1Db25uZWN0VGltaW5nChNSZXNwb25zZVN0YXJ0VGltaW5nChFSZXNwb25zZUVuZFRpbWluZwoLRmV0Y2hUaW1pbmcKFVNvY2lhbFNvdXJjZU5ldHdvcmtJRAoQU29jaWFsU291cmNlUGFnZQoKUGFyYW1QcmljZQoMUGFyYW1PcmRlcklECg1QYXJhbUN1cnJlbmN5Cg9QYXJhbUN1cnJlbmN5SUQKE09wZW5zdGF0U2VydmljZU5hbWUKEk9wZW5zdGF0Q2FtcGFpZ25JRAoMT3BlbnN0YXRBZElEChBPcGVuc3RhdFNvdXJjZUlECglVVE1Tb3VyY2UKCVVUTU1lZGl1bQoLVVRNQ2FtcGFpZ24KClVUTUNvbnRlbnQKB1VUTVRlcm0KB0Zyb21UYWcKCEhhc0dDTElECgtSZWZlcmVySGFzaAoHVVJMSGFzaAoEQ0xJRBKyBQoEOgIQAgoEGgIQAgoGYgQIAhACCgQaAhACCgQ6AhACCgYaBAgBEAIKBCoCEAIKBCoCEAIKBCoCEAIKBDoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQaAhACCgQqAhACCgQaAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgQaAhACCgZiBAgCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgQqAhACCgQaAhACCgQaAhACCgQaAhACCgQ6AhACCgZiBAgCEAIKBCoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBBoCEAIKBmIECAIQAgoEOgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEGgIQAgoEKgIQAgoEKgIQAgoEKgIQAgoEGgIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQqAhACCgQaAhACCgZiBAgCEAIKBDoCEAIKBmIECAIQAgoGYgQIAhACCgQaAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBmIECAIQAgoGYgQIAhACCgZiBAgCEAIKBBoCEAIKBDoCEAIKBDoCEAIKBCoCEAIYAiIQCg4KAAoCCAcKAggPCgIIFDoGCgRoaXRzGhoKCBIGCgISACIACgoSCAoEEgIIASIAEgIAASIMCgowAToGGgQKAjgBIiAKHggBMAE6GBoWWhQKBDoCEAESChIICgQSAggCIgAYAiIgCh4IAjABOhgaFloUCgRaAhABEgoSCAoEEgIIAyIAGAIqCBIGCgISACIAKgoSCAoEEgIIASIAGggSBgoCEgAiABoKEggKBBICCAEiABoKEggKBBICCAIiABoKEggKBBICCAMiABoKEggKBBICCAQiABoOCgoSCAoEEgIIAiIAEAMyBAoCOAoSB1dhdGNoSUQSCENsaWVudElQEgFjEhNzdW0oaGl0cy5Jc1JlZnJlc2gpEhlhdmcoaGl0cy5SZXNvbHV0aW9uV2lkdGgpMg4QTSoKZGF0YWZ1c2lvbg==";

::substrait::Plan decodePlan(std::string_view encodedPlan) {
  const auto serialized = bytedance::bolt::encoding::Base64::decode(
      std::string(encodedPlan));
  ::substrait::Plan plan;
  EXPECT_TRUE(plan.ParseFromString(serialized));
  return plan;
}

::substrait::AggregateRel* findAggregate(::substrait::Rel* rel) {
  if (rel == nullptr) {
    return nullptr;
  }
  switch (rel->rel_type_case()) {
    case ::substrait::Rel::kAggregate:
      return rel->mutable_aggregate();
    case ::substrait::Rel::kProject:
      return findAggregate(rel->mutable_project()->mutable_input());
    case ::substrait::Rel::kFilter:
      return findAggregate(rel->mutable_filter()->mutable_input());
    case ::substrait::Rel::kFetch:
      return findAggregate(rel->mutable_fetch()->mutable_input());
    case ::substrait::Rel::kSort:
      return findAggregate(rel->mutable_sort()->mutable_input());
    default:
      return nullptr;
  }
}

std::string findExtensionName(
    const ::substrait::Plan& plan,
    uint32_t functionReference) {
  for (const auto& extension : plan.extensions()) {
    if (!extension.has_extension_function()) {
      continue;
    }
    if (extension.extension_function().function_anchor() == functionReference) {
      return extension.extension_function().name();
    }
  }
  return {};
}

::substrait::Type makeI64Type() {
  ::substrait::Type type;
  type.mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);
  return type;
}

::substrait::Type makeI16Type() {
  ::substrait::Type type;
  type.mutable_i16()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);
  return type;
}

::substrait::Type makeI32Type() {
  ::substrait::Type type;
  type.mutable_i32()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);
  return type;
}

::substrait::Type makeFp64Type() {
  ::substrait::Type type;
  type.mutable_fp64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);
  return type;
}

::substrait::Type makeStringType() {
  ::substrait::Type type;
  type.mutable_string()->set_type_variation_reference(2);
  type.mutable_string()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);
  return type;
}

::substrait::Expression makeFieldSelection(int32_t field) {
  ::substrait::Expression expression;
  auto* selection = expression.mutable_selection();
  selection->mutable_root_reference();
  selection->mutable_direct_reference()->mutable_struct_field()->set_field(field);
  return expression;
}

::substrait::Expression makeI64Literal(int64_t value) {
  ::substrait::Expression expression;
  expression.mutable_literal()->set_i64(value);
  return expression;
}

::substrait::Expression makeStringLiteral(std::string_view value) {
  ::substrait::Expression expression;
  expression.mutable_literal()->set_string(std::string(value));
  return expression;
}

::substrait::Expression makeCastExpression(
    ::substrait::Expression input,
    ::substrait::Type type) {
  ::substrait::Expression expression;
  auto* cast = expression.mutable_cast();
  cast->mutable_input()->Swap(&input);
  cast->mutable_type()->CopyFrom(type);
  cast->set_failure_behavior(
      ::substrait::Expression_Cast_FailureBehavior_FAILURE_BEHAVIOR_THROW_EXCEPTION);
  return expression;
}

::substrait::Expression makeScalarFunctionExpression(
    uint32_t functionReference,
    std::initializer_list<::substrait::Expression> arguments) {
  ::substrait::Expression expression;
  auto* scalarFunction = expression.mutable_scalar_function();
  scalarFunction->set_function_reference(functionReference);
  for (const auto& argument : arguments) {
    scalarFunction->add_arguments()->mutable_value()->CopyFrom(argument);
  }
  return expression;
}

::substrait::Plan makeSingleProjectPlan(
    std::string_view functionName,
    uint32_t functionReference,
    std::initializer_list<::substrait::Type> inputTypes,
    const ::substrait::Expression& projectExpression) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(1);
  extension->set_function_anchor(functionReference);
  extension->set_name(std::string(functionName));

  auto* relation = plan.add_relations()->mutable_root()->mutable_input();
  auto* project = relation->mutable_project();
  project->add_expressions()->CopyFrom(projectExpression);

  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema()->mutable_struct_();
  for (const auto& inputType : inputTypes) {
    schema->add_types()->CopyFrom(inputType);
  }
  return plan;
}

} // namespace

TEST(SubstraitPlanRewriterTest, normalizesCountStarAggregatePhaseAndType) {
  auto plan = decodePlan(kCountStarPlanBase64);
  ASSERT_GE(plan.relations_size(), 1);
  ASSERT_TRUE(plan.relations(0).has_root());
  ASSERT_TRUE(plan.relations(0).root().has_input());
  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  ASSERT_TRUE(plan.relations(0).root().input().project().has_input());
  ASSERT_TRUE(plan.relations(0).root().input().project().input().has_aggregate());
  auto* aggregate =
      plan.mutable_relations(0)
          ->mutable_root()
          ->mutable_input()
          ->mutable_project()
          ->mutable_input()
          ->mutable_aggregate();
  ASSERT_GE(aggregate->measures_size(), 1);
  ASSERT_TRUE(aggregate->measures(0).has_measure());
  ASSERT_EQ(1, aggregate->measures(0).measure().arguments_size());
  ASSERT_TRUE(aggregate->measures(0).measure().arguments(0).value().has_literal());
  ASSERT_TRUE(aggregate->measures(0).measure().arguments(0).value().literal().has_i64());
  EXPECT_EQ(1, aggregate->measures(0).measure().arguments(0).value().literal().i64());
  auto* function = aggregate->mutable_measures(0)->mutable_measure();

  function->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  function->clear_output_type();

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_NE(0, function->function_reference());
  EXPECT_EQ(::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT, function->phase());
  EXPECT_NE(0, function->function_reference());
  EXPECT_EQ(0, function->arguments_size());
  ASSERT_TRUE(function->has_output_type());
  EXPECT_TRUE(function->output_type().has_i64());
  EXPECT_EQ(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED,
      function->output_type().i64().nullability());
}

TEST(SubstraitPlanRewriterTest, infersLengthOutputTypeForStringInputs) {
  auto plan = makeSingleProjectPlan(
      "length",
      0,
      {makeStringType()},
      makeScalarFunctionExpression(0, {makeFieldSelection(0)}));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  const auto& expression =
      plan.relations(0).root().input().project().expressions(0);
  ASSERT_TRUE(expression.has_scalar_function());
  ASSERT_TRUE(expression.scalar_function().has_output_type())
      << expression.DebugString();
  EXPECT_TRUE(expression.scalar_function().output_type().has_i64())
      << expression.DebugString();
}

TEST(SubstraitPlanRewriterTest, infersRegexpReplaceOutputTypeForStringInputs) {
  auto plan = makeSingleProjectPlan(
      "regexp_replace",
      1,
      {makeStringType()},
      makeScalarFunctionExpression(
          1,
          {makeFieldSelection(0),
           makeStringLiteral("a"),
           makeStringLiteral("b")}));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  const auto& expression =
      plan.relations(0).root().input().project().expressions(0);
  ASSERT_TRUE(expression.has_scalar_function());
  ASSERT_TRUE(expression.scalar_function().has_output_type())
      << expression.DebugString();
  EXPECT_TRUE(expression.scalar_function().output_type().has_string())
      << expression.DebugString();
}

TEST(SubstraitPlanRewriterTest, infersPlusOutputTypeFromNumericArguments) {
  auto plan = makeSingleProjectPlan(
      "plus",
      1,
      {makeI16Type()},
      makeScalarFunctionExpression(
          1, {makeFieldSelection(0), makeI64Literal(1)}));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  const auto& expression =
      plan.relations(0).root().input().project().expressions(0);
  ASSERT_TRUE(expression.has_scalar_function());
  ASSERT_TRUE(expression.scalar_function().has_output_type())
      << expression.DebugString();
  EXPECT_TRUE(expression.scalar_function().output_type().has_i64())
      << expression.DebugString();
}

TEST(SubstraitPlanRewriterTest, normalizesScalarFunctionNestedInsideCast) {
  auto plan = makeSingleProjectPlan(
      "length",
      0,
      {makeStringType()},
      makeCastExpression(
          makeScalarFunctionExpression(0, {makeFieldSelection(0)}), makeFp64Type()));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  const auto& expression =
      plan.relations(0).root().input().project().expressions(0);
  ASSERT_TRUE(expression.has_cast());
  ASSERT_TRUE(expression.cast().input().has_scalar_function())
      << expression.DebugString();
  const auto& nested = expression.cast().input().scalar_function();
  EXPECT_NE(0, nested.function_reference()) << expression.DebugString();
  ASSERT_TRUE(nested.has_output_type()) << expression.DebugString();
  EXPECT_TRUE(nested.output_type().has_i64()) << expression.DebugString();
}

TEST(SubstraitPlanRewriterTest, normalizesGroupedCountStarAggregatePhase) {
  auto plan = decodePlan(kGroupedCountPlanBase64);
  ASSERT_GE(plan.relations_size(), 1);
  ASSERT_TRUE(plan.relations(0).has_root());
  ASSERT_TRUE(plan.relations(0).root().has_input());
  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  ASSERT_TRUE(plan.relations(0).root().input().project().has_input());
  ASSERT_TRUE(plan.relations(0).root().input().project().input().has_aggregate());
  auto* aggregate =
      plan.mutable_relations(0)
          ->mutable_root()
          ->mutable_input()
          ->mutable_project()
          ->mutable_input()
          ->mutable_aggregate();
  ASSERT_GE(aggregate->measures_size(), 1);
  auto* function = aggregate->mutable_measures(0)->mutable_measure();

  function->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  function->clear_output_type();

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_NE(0, function->function_reference());
  EXPECT_EQ(::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT, function->phase());
  ASSERT_TRUE(function->has_output_type());
  EXPECT_TRUE(function->output_type().has_i64());
  EXPECT_EQ(0, function->arguments_size());
  ASSERT_EQ(1, aggregate->groupings_size());
  ASSERT_EQ(1, aggregate->groupings(0).grouping_expressions_size());
  EXPECT_TRUE(
      aggregate->groupings(0)
          .grouping_expressions(0)
          .has_selection());
}

TEST(SubstraitPlanRewriterTest, assignsAnchorsAndPhasesToSupportedAggregates) {
  auto plan = decodePlan(kSumCountAvgPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_EQ(3, aggregate->measures_size());

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  for (int i = 0; i < aggregate->measures_size(); ++i) {
    const auto& measure = aggregate->measures(i).measure();
    EXPECT_NE(0, measure.function_reference()) << i;
    EXPECT_EQ(::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT, measure.phase())
        << i;
    ASSERT_TRUE(measure.has_output_type()) << i;
  }
  EXPECT_EQ(0, aggregate->measures(1).measure().arguments_size());
  EXPECT_TRUE(aggregate->measures(2).measure().output_type().has_fp64());
}

TEST(SubstraitPlanRewriterTest, overridesAvgOutputTypeToDouble) {
  auto plan = decodePlan(kSumCountAvgPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_EQ(3, aggregate->measures_size());

  auto* avgMeasure = aggregate->mutable_measures(2)->mutable_measure();
  avgMeasure->mutable_output_type()->mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(avgMeasure->has_output_type());
  EXPECT_TRUE(avgMeasure->output_type().has_fp64());
  EXPECT_EQ(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED,
      avgMeasure->output_type().fp64().nullability());
}

TEST(SubstraitPlanRewriterTest, materializesNonTrivialAggregateArguments) {
  auto plan = decodePlan(kSumCountAvgPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_FALSE(aggregate->input().has_project());
  ASSERT_TRUE(aggregate->measures(0).measure().arguments(0).value().has_cast());
  ASSERT_TRUE(aggregate->measures(2).measure().arguments(0).value().has_cast());

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(aggregate->input().has_project());
  const auto& project = aggregate->input().project();
  ASSERT_GE(project.expressions_size(), 4);
  EXPECT_TRUE(project.expressions(2).has_cast());
  EXPECT_TRUE(project.expressions(3).has_cast());
  EXPECT_EQ(
      "sum:i64",
      findExtensionName(plan, aggregate->measures(0).measure().function_reference()));
  EXPECT_EQ(
      "avg:fp64",
      findExtensionName(plan, aggregate->measures(2).measure().function_reference()));
  EXPECT_TRUE(aggregate->measures(0).measure().arguments(0).value().has_selection());
  EXPECT_TRUE(aggregate->measures(2).measure().arguments(0).value().has_selection());
}

TEST(SubstraitPlanRewriterTest, clickBenchQ9KeepsIntegralSumAndDoubleAvg) {
  auto plan = decodePlan(kClickBenchQ9PlanBase64);

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_NE(nullptr, aggregate);
  ASSERT_TRUE(aggregate->input().has_project());
  const auto& project = aggregate->input().project();
  ASSERT_GE(project.expressions_size(), 2);
  ASSERT_EQ(4, aggregate->measures_size());

  const auto& sumExpr = project.expressions(project.expressions_size() - 2);
  const auto& avgExpr = project.expressions(project.expressions_size() - 1);
  EXPECT_TRUE(sumExpr.has_cast()) << sumExpr.DebugString();
  EXPECT_TRUE(sumExpr.cast().type().has_i64()) << sumExpr.DebugString();
  EXPECT_FALSE(sumExpr.cast().type().has_fp64()) << sumExpr.DebugString();
  EXPECT_TRUE(avgExpr.has_cast()) << avgExpr.DebugString();
  EXPECT_TRUE(avgExpr.cast().type().has_fp64()) << avgExpr.DebugString();

  EXPECT_EQ(
      "sum:i64",
      findExtensionName(plan, aggregate->measures(0).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(0).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(0).measure().output_type().has_i64());

  EXPECT_EQ(
      "avg:fp64",
      findExtensionName(plan, aggregate->measures(2).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(2).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(2).measure().output_type().has_fp64());

  EXPECT_EQ(
      "count",
      findExtensionName(plan, aggregate->measures(1).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(1).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(1).measure().output_type().has_i64());

  EXPECT_EQ(
      "count",
      findExtensionName(plan, aggregate->measures(3).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(3).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(3).measure().output_type().has_i64());
}

TEST(SubstraitPlanRewriterTest, clickBenchQ32KeepsIntegralSumAndDoubleAvg) {
  auto plan = decodePlan(kClickBenchQ32PlanBase64);

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_NE(nullptr, aggregate);
  ASSERT_TRUE(aggregate->input().has_project());
  const auto& project = aggregate->input().project();
  ASSERT_GE(project.expressions_size(), 2);
  ASSERT_EQ(3, aggregate->measures_size());

  const auto& sumExpr = project.expressions(project.expressions_size() - 2);
  const auto& avgExpr = project.expressions(project.expressions_size() - 1);
  EXPECT_TRUE(sumExpr.has_cast()) << sumExpr.DebugString();
  EXPECT_TRUE(sumExpr.cast().type().has_i64()) << sumExpr.DebugString();
  EXPECT_FALSE(sumExpr.cast().type().has_fp64()) << sumExpr.DebugString();
  EXPECT_TRUE(avgExpr.has_cast()) << avgExpr.DebugString();
  EXPECT_TRUE(avgExpr.cast().type().has_fp64()) << avgExpr.DebugString();

  EXPECT_EQ(
      "sum:i64",
      findExtensionName(plan, aggregate->measures(1).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(1).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(1).measure().output_type().has_i64());

  EXPECT_EQ(
      "avg:fp64",
      findExtensionName(plan, aggregate->measures(2).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(2).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(2).measure().output_type().has_fp64());

  EXPECT_EQ(
      "count",
      findExtensionName(plan, aggregate->measures(0).measure().function_reference()));
  ASSERT_TRUE(aggregate->measures(0).measure().has_output_type());
  EXPECT_TRUE(aggregate->measures(0).measure().output_type().has_i64());
}

TEST(SubstraitPlanRewriterTest, assignsAnchorAndPhaseToDistinctCount) {
  auto plan = decodePlan(kDistinctCountPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_EQ(1, aggregate->measures_size());

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  const auto& measure = aggregate->measures(0).measure();
  EXPECT_NE(0, measure.function_reference());
  EXPECT_EQ(::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT, measure.phase());
  EXPECT_EQ(
      ::substrait::AggregateFunction::AGGREGATION_INVOCATION_ALL,
      measure.invocation());
}

TEST(
    SubstraitPlanRewriterTest,
    assignsOutputTypeToDistinctCountWithTypedExtensionName) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_function_anchor(1);
  extension->set_name("count:str");

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* read = aggregate->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("Title");
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());

  auto* measure = aggregate->add_measures()->mutable_measure();
  measure->set_function_reference(1);
  measure->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  measure->set_invocation(
      ::substrait::AggregateFunction::AGGREGATION_INVOCATION_DISTINCT);
  measure->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  measure->clear_output_type();

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(measure->has_output_type()) << measure->DebugString();
  EXPECT_TRUE(measure->output_type().has_i64()) << measure->DebugString();
  EXPECT_EQ(::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT, measure->phase());
  EXPECT_EQ(
      ::substrait::AggregateFunction::AGGREGATION_INVOCATION_DISTINCT,
      measure->invocation());
}

TEST(SubstraitPlanRewriterTest, assignsAnchorAndPhaseToMinMax) {
  auto plan = decodePlan(kMinMaxPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_EQ(2, aggregate->measures_size());

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  for (int i = 0; i < aggregate->measures_size(); ++i) {
    const auto& measure = aggregate->measures(i).measure();
    EXPECT_NE(0, measure.function_reference()) << i;
    EXPECT_EQ(::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT, measure.phase())
        << i;
    ASSERT_TRUE(measure.has_output_type()) << i;
    EXPECT_TRUE(measure.output_type().has_date())
        << i << " name=" << findExtensionName(plan, measure.function_reference())
        << " arg=" << measure.arguments(0).value().DebugString()
        << " output=" << measure.output_type().DebugString();
  }
}

TEST(SubstraitPlanRewriterTest, assignsAnchorsToReadFilterScalarFunctions) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_name("equal");

  auto* read =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("UserID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());

  auto* scalar = read->mutable_filter()->mutable_scalar_function();
  auto* lhs = scalar->add_arguments()->mutable_value();
  lhs->CopyFrom(makeFieldSelection(0));
  auto* rhs = scalar->add_arguments()->mutable_value();
  rhs->CopyFrom(makeI64Literal(42));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_EQ(1, plan.extensions_size());
  ASSERT_TRUE(plan.extensions(0).has_extension_function());
  const auto anchor = plan.extensions(0).extension_function().function_anchor();
  EXPECT_NE(0, anchor);
  ASSERT_TRUE(plan.relations(0).has_root());
  ASSERT_TRUE(plan.relations(0).root().has_input());
  ASSERT_TRUE(plan.relations(0).root().input().has_read());
  ASSERT_TRUE(plan.relations(0).root().input().read().has_filter());
  ASSERT_TRUE(plan.relations(0).root().input().read().filter().has_scalar_function());
  EXPECT_EQ(
      anchor,
      plan.relations(0)
          .root()
          .input()
          .read()
          .filter()
          .scalar_function()
          .function_reference());
}

TEST(SubstraitPlanRewriterTest, reusesMissingAnchorForRepeatedPredicateShapes) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_name("equal");

  auto* filter =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_filter();
  auto* read = filter->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("UserID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());

  auto* rootScalar = filter->mutable_condition()->mutable_scalar_function();
  auto* rootLhs = rootScalar->add_arguments()->mutable_value();
  rootLhs->CopyFrom(makeFieldSelection(0));
  auto* rootRhs = rootScalar->add_arguments()->mutable_value();
  rootRhs->CopyFrom(makeI64Literal(42));

  auto* readScalar = read->mutable_filter()->mutable_scalar_function();
  auto* readLhs = readScalar->add_arguments()->mutable_value();
  readLhs->CopyFrom(makeFieldSelection(0));
  auto* readRhs = readScalar->add_arguments()->mutable_value();
  readRhs->CopyFrom(makeI64Literal(42));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_filter());
  ASSERT_TRUE(plan.relations(0).root().input().filter().has_condition());
  ASSERT_TRUE(
      plan.relations(0).root().input().filter().condition().has_scalar_function());
  ASSERT_TRUE(plan.relations(0).root().input().filter().input().has_read());
  ASSERT_TRUE(plan.relations(0).root().input().filter().input().read().has_filter());
  ASSERT_TRUE(
      plan.relations(0).root().input().filter().input().read().filter().has_scalar_function());

  const auto& rewrittenRoot =
      plan.relations(0).root().input().filter().condition().scalar_function();
  const auto& rewrittenRead =
      plan.relations(0).root().input().filter().input().read().filter().scalar_function();
  ASSERT_NE(0, rewrittenRoot.function_reference());
  EXPECT_EQ(rewrittenRoot.function_reference(), rewrittenRead.function_reference());
  EXPECT_TRUE(rewrittenRoot.has_output_type());
  EXPECT_TRUE(rewrittenRoot.output_type().has_bool_());
  EXPECT_TRUE(rewrittenRead.has_output_type());
  EXPECT_TRUE(rewrittenRead.output_type().has_bool_());
}

TEST(SubstraitPlanRewriterTest, rewritesDatePartMinuteExtractionToSupportedMinuteFunction) {
  ::substrait::Plan plan;

  auto* datePartExtension = plan.add_extensions()->mutable_extension_function();
  datePartExtension->set_extension_uri_reference(uint32_t(-1));
  datePartExtension->set_name("date_part");

  auto* fromUnixtimeExtension = plan.add_extensions()->mutable_extension_function();
  fromUnixtimeExtension->set_extension_uri_reference(uint32_t(-1));
  fromUnixtimeExtension->set_name("from_unixtime");

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("EventTime");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());

  auto* datePart = project->add_expressions()->mutable_scalar_function();
  datePart->set_function_reference(1);
  auto* part = datePart->add_arguments()->mutable_value();
  part->CopyFrom(makeStringLiteral("minute"));
  auto* inner = datePart->add_arguments()->mutable_value()->mutable_scalar_function();
  inner->set_function_reference(2);
  auto* innerArg = inner->add_arguments()->mutable_value();
  innerArg->CopyFrom(makeFieldSelection(0));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_EQ("minute", plan.extensions(0).extension_function().name());
  EXPECT_EQ("from_unixtime", plan.extensions(1).extension_function().name());
  EXPECT_NE(0, datePart->function_reference());
  EXPECT_EQ(1, datePart->arguments_size());
  EXPECT_TRUE(datePart->output_type().has_i64());
  ASSERT_TRUE(datePart->arguments(0).value().has_scalar_function());
  const auto& rewrittenInner = datePart->arguments(0).value().scalar_function();
  EXPECT_NE(0, rewrittenInner.function_reference());
  ASSERT_TRUE(rewrittenInner.arguments(0).value().has_cast());
  EXPECT_TRUE(rewrittenInner.arguments(0).value().cast().type().has_fp64());
}

TEST(SubstraitPlanRewriterTest, castsMinusOperandsToBigintForSupportedArithmetic) {
  ::substrait::Plan plan;

  auto* minusExtension = plan.add_extensions()->mutable_extension_function();
  minusExtension->set_extension_uri_reference(uint32_t(-1));
  minusExtension->set_name("minus");

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("ClientIP");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());

  auto* minus = project->add_expressions()->mutable_scalar_function();
  minus->set_function_reference(1);
  auto* lhs = minus->add_arguments()->mutable_value();
  lhs->CopyFrom(makeFieldSelection(0));
  auto* rhs = minus->add_arguments()->mutable_value();
  rhs->CopyFrom(makeI64Literal(1));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_NE(0, minus->function_reference());
  EXPECT_TRUE(minus->output_type().has_i64());
  ASSERT_TRUE(minus->arguments(0).value().has_cast());
  ASSERT_TRUE(minus->arguments(1).value().has_cast());
  EXPECT_TRUE(minus->arguments(0).value().cast().type().has_i64());
  EXPECT_TRUE(minus->arguments(1).value().cast().type().has_i64());
}

TEST(SubstraitPlanRewriterTest, canonicalizesAddToPlusAndCastsIntegralArguments) {
  ::substrait::Plan plan;

  auto* addExtension = plan.add_extensions()->mutable_extension_function();
  addExtension->set_extension_uri_reference(uint32_t(-1));
  addExtension->set_name("add");

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("CounterID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());

  auto* add = project->add_expressions()->mutable_scalar_function();
  add->set_function_reference(1);
  add->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  add->add_arguments()->mutable_value()->CopyFrom(makeI64Literal(1));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_EQ("plus", plan.extensions(0).extension_function().name());
  EXPECT_EQ("plus", findExtensionName(plan, add->function_reference()));
  EXPECT_TRUE(add->output_type().has_i64());
  ASSERT_EQ(2, add->arguments_size());
  EXPECT_TRUE(add->arguments(0).value().has_cast());
  EXPECT_TRUE(add->arguments(1).value().has_cast());
  EXPECT_TRUE(add->arguments(0).value().cast().type().has_i64());
  EXPECT_TRUE(add->arguments(1).value().cast().type().has_i64());
}

TEST(SubstraitPlanRewriterTest, canonicalizesEqualToEqAndCastsIntegralArguments) {
  ::substrait::Plan plan;

  auto* equalExtension = plan.add_extensions()->mutable_extension_function();
  equalExtension->set_extension_uri_reference(uint32_t(-1));
  equalExtension->set_name("equal");

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("RegionID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());

  auto* equal = project->add_expressions()->mutable_scalar_function();
  equal->set_function_reference(1);
  equal->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  auto* rhs = equal->add_arguments()->mutable_value();
  rhs->mutable_literal()->set_i32(62);

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_EQ("eq", plan.extensions(0).extension_function().name());
  EXPECT_EQ("eq", findExtensionName(plan, equal->function_reference()));
  EXPECT_TRUE(equal->output_type().has_bool_());
  ASSERT_EQ(2, equal->arguments_size());
  EXPECT_TRUE(equal->arguments(0).value().has_cast());
  EXPECT_TRUE(equal->arguments(1).value().has_cast());
  EXPECT_TRUE(equal->arguments(0).value().cast().type().has_i64());
  EXPECT_TRUE(equal->arguments(1).value().cast().type().has_i64());
}

TEST(SubstraitPlanRewriterTest, usesZeroBasedProjectEmitMappingForAggregateTypes) {
  ::substrait::Plan plan;

  auto* minExtension = plan.add_extensions()->mutable_extension_function();
  minExtension->set_extension_uri_reference(uint32_t(-1));
  minExtension->set_name("min");

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* project = aggregate->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("RegionID");
  schema->add_names("URL");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());

  project->add_expressions()->CopyFrom(makeFieldSelection(0));
  project->add_expressions()->CopyFrom(makeFieldSelection(1));
  project->mutable_common()->mutable_emit()->add_output_mapping(1);

  auto* measure = aggregate->add_measures()->mutable_measure();
  measure->set_function_reference(1);
  measure->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  measure->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  measure->clear_output_type();

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(measure->has_output_type());
  EXPECT_TRUE(measure->output_type().has_string());
}

TEST(SubstraitPlanRewriterTest, remapsReadFilterSelectionsThroughProjection) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_name("equal");

  auto* read =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("WatchID");
  schema->add_names("SearchPhrase");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());
  auto* stringType = schema->mutable_struct_()->add_types();
  stringType->mutable_string()->set_type_variation_reference(2);
  stringType->mutable_string()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(1);

  auto* scalar = read->mutable_filter()->mutable_scalar_function();
  auto* lhs = scalar->add_arguments()->mutable_value();
  lhs->CopyFrom(makeFieldSelection(0));
  auto* rhs = scalar->add_arguments()->mutable_value();
  rhs->mutable_literal()->set_string("");

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().read().filter().has_scalar_function());
  const auto& filter = plan.relations(0).root().input().read().filter().scalar_function();
  ASSERT_EQ(2, filter.arguments_size());
  ASSERT_TRUE(filter.arguments(0).value().has_selection());
  EXPECT_EQ(
      1,
      filter.arguments(0)
          .value()
          .selection()
          .direct_reference()
          .struct_field()
          .field());
}

TEST(SubstraitPlanRewriterTest, remapsFilterRelSelectionsThroughReadProjection) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_name("equal");

  auto* filter =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_filter();
  auto* read = filter->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("WatchID");
  schema->add_names("SearchPhrase");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());
  auto* stringType = schema->mutable_struct_()->add_types();
  stringType->mutable_string()->set_type_variation_reference(2);
  stringType->mutable_string()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(1);

  auto* scalar = filter->mutable_condition()->mutable_scalar_function();
  auto* lhs = scalar->add_arguments()->mutable_value();
  lhs->CopyFrom(makeFieldSelection(0));
  auto* rhs = scalar->add_arguments()->mutable_value();
  rhs->mutable_literal()->set_string("");

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_filter());
  ASSERT_TRUE(plan.relations(0).root().input().filter().condition().has_scalar_function());
  const auto& condition =
      plan.relations(0).root().input().filter().condition().scalar_function();
  ASSERT_EQ(2, condition.arguments_size());
  EXPECT_EQ(
      1,
      condition.arguments(0)
          .value()
          .selection()
          .direct_reference()
          .struct_field()
          .field());
}

TEST(SubstraitPlanRewriterTest, remapsProjectSelectionsThroughFilterReadProjection) {
  ::substrait::Plan plan;

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* filter = project->mutable_input()->mutable_filter();
  auto* read = filter->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("CounterID");
  schema->add_names("URL");
  schema->add_names("Referer");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI32Type());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(0);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(2);

  project->add_expressions()->CopyFrom(makeFieldSelection(1));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().has_project());
  const auto& expression = plan.relations(0).root().input().project().expressions(0);
  ASSERT_TRUE(expression.has_selection());
  EXPECT_EQ(
      2,
      expression.selection().direct_reference().struct_field().field());
}

TEST(
    SubstraitPlanRewriterTest,
    preservesAggregateMeasureSelectionsThroughFilterReadProjection) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_name("min");

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* filter = aggregate->mutable_input()->mutable_filter();
  auto* read = filter->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("CounterID");
  schema->add_names("URL");
  schema->add_names("Referer");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI32Type());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(0);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(2);

  auto* measure = aggregate->add_measures()->mutable_measure();
  measure->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(1));
  measure->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  measure->clear_output_type();

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_EQ(1, aggregate->measures_size());
  const auto& argument = aggregate->measures(0).measure().arguments(0).value();
  ASSERT_TRUE(argument.has_selection());
  EXPECT_EQ(
      2,
      argument.selection().direct_reference().struct_field().field());
}

TEST(
    SubstraitPlanRewriterTest,
    remapsGroupingSelectionsThroughFilterReadProjection) {
  ::substrait::Plan plan;

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* filter = aggregate->mutable_input()->mutable_filter();
  auto* read = filter->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("CounterID");
  schema->add_names("URL");
  schema->add_names("Referer");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI32Type());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(1);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(2);

  aggregate->add_groupings()->add_grouping_expressions()->CopyFrom(
      makeFieldSelection(0));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_EQ(1, aggregate->groupings_size());
  ASSERT_EQ(1, aggregate->groupings(0).grouping_expressions_size());
  ASSERT_TRUE(aggregate->groupings(0).grouping_expressions(0).has_selection());
  EXPECT_EQ(
      1,
      aggregate->groupings(0)
          .grouping_expressions(0)
          .selection()
          .direct_reference()
          .struct_field()
          .field());
}

TEST(
    SubstraitPlanRewriterTest,
    preservesReadFilterSelectionsWhenAlreadyBaseSchemaIndexed) {
  ::substrait::Plan plan;
  auto* equalExtension = plan.add_extensions()->mutable_extension_function();
  equalExtension->set_extension_uri_reference(uint32_t(-1));
  equalExtension->set_name("equal");

  auto* andExtension = plan.add_extensions()->mutable_extension_function();
  andExtension->set_extension_uri_reference(uint32_t(-1));
  andExtension->set_name("and");
  andExtension->set_function_anchor(2);

  auto* read =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  for (int i = 0; i <= 61; ++i) {
    schema->add_names("f" + std::to_string(i));
    if (i == 2) {
      schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());
    } else if (i == 15 || i == 61) {
      schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());
    } else {
      schema->mutable_struct_()->add_types()->CopyFrom(makeI32Type());
    }
  }

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(2);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(5);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(6);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(15);
  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(61);

  auto* rootAnd = read->mutable_filter()->mutable_scalar_function();
  rootAnd->set_function_reference(2);

  auto* leftEq = rootAnd->add_arguments()->mutable_value()->mutable_scalar_function();
  auto* leftEqLhs = leftEq->add_arguments()->mutable_value();
  leftEqLhs->CopyFrom(makeFieldSelection(2));
  auto* leftEqRhs = leftEq->add_arguments()->mutable_value();
  leftEqRhs->CopyFrom(makeI64Literal(0));

  auto* rightEq = rootAnd->add_arguments()->mutable_value()->mutable_scalar_function();
  auto* rightEqLhs = rightEq->add_arguments()->mutable_value();
  rightEqLhs->CopyFrom(makeFieldSelection(61));
  auto* rightEqRhs = rightEq->add_arguments()->mutable_value();
  rightEqRhs->CopyFrom(makeI64Literal(0));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(plan.relations(0).root().input().read().filter().has_scalar_function());
  const auto& rewritten =
      plan.relations(0).root().input().read().filter().scalar_function();
  ASSERT_EQ(2, rewritten.arguments_size());
  ASSERT_TRUE(rewritten.arguments(0).value().has_scalar_function());
  const auto& rewrittenLeft =
      rewritten.arguments(0).value().scalar_function();
  ASSERT_EQ(2, rewrittenLeft.arguments_size());
  ASSERT_TRUE(rewrittenLeft.arguments(0).value().has_cast());
  ASSERT_TRUE(rewrittenLeft.arguments(0).value().cast().input().has_selection());
  EXPECT_EQ(
      2,
      rewrittenLeft.arguments(0)
          .value()
          .cast()
          .input()
          .selection()
          .direct_reference()
          .struct_field()
          .field());
}

TEST(SubstraitPlanRewriterTest, infersAggregateOutputTypeFromReadProjection) {
  ::substrait::Plan plan;
  auto* extension = plan.add_extensions()->mutable_extension_function();
  extension->set_extension_uri_reference(uint32_t(-1));
  extension->set_name("min");

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* read = aggregate->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("WatchID");
  schema->add_names("Title");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());
  auto* stringType = schema->mutable_struct_()->add_types();
  stringType->mutable_string()->set_type_variation_reference(2);
  stringType->mutable_string()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(1);

  auto* measure = aggregate->add_measures()->mutable_measure();
  measure->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  measure->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  measure->clear_output_type();

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(measure->has_output_type());
  EXPECT_TRUE(measure->output_type().has_string());
  EXPECT_EQ(
      "min:str",
      findExtensionName(plan, measure->function_reference()));
}

TEST(
    SubstraitPlanRewriterTest,
    annotatesAggregateSignatureAfterProjectedReadArgumentMaterialization) {
  ::substrait::Plan plan;
  auto* minExtension = plan.add_extensions()->mutable_extension_function();
  minExtension->set_extension_uri_reference(uint32_t(-1));
  minExtension->set_name("min");

  auto* lengthExtension = plan.add_extensions()->mutable_extension_function();
  lengthExtension->set_extension_uri_reference(uint32_t(-1));
  lengthExtension->set_function_anchor(2);
  lengthExtension->set_name("length");

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* read = aggregate->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("WatchID");
  schema->add_names("Title");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());
  schema->mutable_struct_()->add_types()->CopyFrom(makeStringType());

  read->mutable_projection()->mutable_select()->add_struct_items()->set_field(1);

  auto* measure = aggregate->add_measures()->mutable_measure();
  measure->set_phase(::substrait::AGGREGATION_PHASE_UNSPECIFIED);
  measure->clear_output_type();
  auto* length = measure->add_arguments()->mutable_value()->mutable_scalar_function();
  length->set_function_reference(2);
  length->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(aggregate->input().has_project());
  ASSERT_EQ(1, aggregate->measures_size());
  ASSERT_EQ(1, aggregate->measures(0).measure().arguments_size());
  ASSERT_TRUE(aggregate->measures(0).measure().arguments(0).value().has_selection())
      << aggregate->measures(0).measure().DebugString();
  ASSERT_TRUE(measure->has_output_type()) << measure->DebugString();
  EXPECT_TRUE(measure->output_type().has_i64()) << measure->DebugString();
  EXPECT_EQ("min:i64", findExtensionName(plan, measure->function_reference()));

  const auto& project = aggregate->input().project();
  ASSERT_GE(project.expressions_size(), 2);
  const auto& materialized = project.expressions(project.expressions_size() - 1);
  ASSERT_TRUE(materialized.has_scalar_function()) << materialized.DebugString();
  ASSERT_TRUE(materialized.scalar_function().has_output_type())
      << materialized.DebugString();
  EXPECT_TRUE(materialized.scalar_function().output_type().has_i64())
      << materialized.DebugString();
}

TEST(SubstraitPlanRewriterTest, rewritesNestedIfThenPredicates) {
  ::substrait::Plan plan;
  auto* equalExtension = plan.add_extensions()->mutable_extension_function();
  equalExtension->set_extension_uri_reference(uint32_t(-1));
  equalExtension->set_name("equal");

  auto* andExtension = plan.add_extensions()->mutable_extension_function();
  andExtension->set_extension_uri_reference(uint32_t(-1));
  andExtension->set_name("and");
  andExtension->set_function_anchor(2);

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("SearchEngineID");
  schema->add_names("AdvEngineID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());
  schema->mutable_struct_()->add_types()->CopyFrom(makeI64Type());

  auto* ifThen = project->add_expressions()->mutable_if_then();
  auto* ifClause = ifThen->add_ifs();
  auto* andFn = ifClause->mutable_if_()->mutable_scalar_function();
  andFn->set_function_reference(2);

  auto* leftEq = andFn->add_arguments()->mutable_value()->mutable_scalar_function();
  auto* leftEqLhs = leftEq->add_arguments()->mutable_value();
  leftEqLhs->CopyFrom(makeFieldSelection(0));
  auto* leftEqRhs = leftEq->add_arguments()->mutable_value();
  leftEqRhs->CopyFrom(makeI64Literal(0));

  auto* rightEq = andFn->add_arguments()->mutable_value()->mutable_scalar_function();
  auto* rightEqLhs = rightEq->add_arguments()->mutable_value();
  rightEqLhs->CopyFrom(makeFieldSelection(1));
  auto* rightEqRhs = rightEq->add_arguments()->mutable_value();
  rightEqRhs->CopyFrom(makeI64Literal(0));

  ifClause->mutable_then()->CopyFrom(makeStringLiteral("src"));
  ifThen->mutable_else_()->CopyFrom(makeStringLiteral(""));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  const auto equalAnchor = plan.extensions(0).extension_function().function_anchor();
  EXPECT_NE(0, equalAnchor);
  ASSERT_TRUE(project->expressions(0).has_if_then());
  const auto& rewrittenAnd = project->expressions(0).if_then().ifs(0).if_().scalar_function();
  ASSERT_EQ(2, rewrittenAnd.arguments_size());
  EXPECT_EQ(
      equalAnchor,
      rewrittenAnd.arguments(0).value().scalar_function().function_reference());
  EXPECT_EQ(
      equalAnchor,
      rewrittenAnd.arguments(1).value().scalar_function().function_reference());
}

TEST(SubstraitPlanRewriterTest, reusesSingleMissingScalarAnchorAcrossCallsites) {
  ::substrait::Plan plan;
  auto* notEqualExtension = plan.add_extensions()->mutable_extension_function();
  notEqualExtension->set_extension_uri_reference(uint32_t(-1));
  notEqualExtension->set_name("not_equal");

  auto* andExtension = plan.add_extensions()->mutable_extension_function();
  andExtension->set_extension_uri_reference(uint32_t(-1));
  andExtension->set_name("and");
  andExtension->set_function_anchor(2);

  auto* read =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("URL");
  auto* stringType = schema->mutable_struct_()->add_types();
  stringType->mutable_string()->set_type_variation_reference(2);
  stringType->mutable_string()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);

  auto* andFn = read->mutable_filter()->mutable_scalar_function();
  andFn->set_function_reference(2);

  auto* leftNeq = andFn->add_arguments()->mutable_value()->mutable_scalar_function();
  auto* leftNeqLhs = leftNeq->add_arguments()->mutable_value();
  leftNeqLhs->CopyFrom(makeFieldSelection(0));
  auto* leftNeqRhs = leftNeq->add_arguments()->mutable_value();
  leftNeqRhs->CopyFrom(makeStringLiteral(""));

  auto* rightNeq = andFn->add_arguments()->mutable_value()->mutable_scalar_function();
  auto* rightNeqLhs = rightNeq->add_arguments()->mutable_value();
  rightNeqLhs->CopyFrom(makeFieldSelection(0));
  auto* rightNeqRhs = rightNeq->add_arguments()->mutable_value();
  rightNeqRhs->CopyFrom(makeStringLiteral("x"));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  const auto notEqualAnchor = plan.extensions(0).extension_function().function_anchor();
  EXPECT_NE(0, notEqualAnchor);
  ASSERT_TRUE(read->filter().has_scalar_function());
  const auto& rewrittenAnd = read->filter().scalar_function();
  ASSERT_EQ(2, rewrittenAnd.arguments_size());
  EXPECT_EQ(
      notEqualAnchor,
      rewrittenAnd.arguments(0).value().scalar_function().function_reference());
  EXPECT_EQ(
      notEqualAnchor,
      rewrittenAnd.arguments(1).value().scalar_function().function_reference());
}

TEST(SubstraitPlanRewriterTest, reusesExistingScalarAnchorForZeroRefPlusCalls) {
  ::substrait::Plan plan;
  auto* addExtension = plan.add_extensions()->mutable_extension_function();
  addExtension->set_extension_uri_reference(uint32_t(-1));
  addExtension->set_function_anchor(7);
  addExtension->set_name("add");

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("ResolutionWidth");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());

  auto* add = project->add_expressions()->mutable_scalar_function();
  add->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  add->add_arguments()->mutable_value()->CopyFrom(makeI64Literal(1));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_EQ(7, add->function_reference());
  EXPECT_EQ("plus", findExtensionName(plan, add->function_reference()));
}

TEST(SubstraitPlanRewriterTest, reusesSingleUnboundAggregateNameAcrossMeasures) {
  ::substrait::Plan plan;
  auto* addExtension = plan.add_extensions()->mutable_extension_function();
  addExtension->set_extension_uri_reference(uint32_t(-1));
  addExtension->set_function_anchor(7);
  addExtension->set_name("add");

  auto* sumExtension = plan.add_extensions()->mutable_extension_function();
  sumExtension->set_extension_uri_reference(uint32_t(-1));
  sumExtension->set_name("sum");

  auto* aggregate =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_aggregate();
  auto* project = aggregate->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("ResolutionWidth");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());

  auto* castExpr = project->add_expressions()->mutable_cast();
  castExpr->mutable_input()->CopyFrom(makeFieldSelection(0));
  castExpr->mutable_type()->mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_NULLABLE);

  auto* measure0 = aggregate->add_measures()->mutable_measure();
  measure0->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));

  ::substrait::Expression plusExpression;
  auto* plus = plusExpression.mutable_scalar_function();
  plus->set_function_reference(0);
  plus->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  plus->add_arguments()->mutable_value()->CopyFrom(makeI64Literal(1));
  auto* measure1 = aggregate->add_measures()->mutable_measure();
  measure1->add_arguments()->mutable_value()->CopyFrom(plusExpression);

  auto* measure2 = aggregate->add_measures()->mutable_measure();
  auto* plus2 = measure2->add_arguments()->mutable_value()->mutable_scalar_function();
  plus2->set_function_reference(0);
  plus2->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  plus2->add_arguments()->mutable_value()->CopyFrom(makeI64Literal(2));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_EQ(3, aggregate->measures_size());
  for (int i = 0; i < aggregate->measures_size(); ++i) {
    const auto& measure = aggregate->measures(i).measure();
    EXPECT_NE(0, measure.function_reference()) << i;
    EXPECT_EQ("sum:i16", findExtensionName(plan, measure.function_reference()))
        << i;
  }
}

TEST(SubstraitPlanRewriterTest, castsLengthArgumentToString) {
  ::substrait::Plan plan;
  auto* lengthExtension = plan.add_extensions()->mutable_extension_function();
  lengthExtension->set_extension_uri_reference(uint32_t(-1));
  lengthExtension->set_function_anchor(1);
  lengthExtension->set_name("length");

  auto* project =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_project();
  auto* read = project->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("CounterID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI16Type());

  auto* length = project->add_expressions()->mutable_scalar_function();
  length->set_function_reference(1);
  length->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_EQ(1, length->arguments_size());
  EXPECT_TRUE(length->arguments(0).value().has_cast());
  EXPECT_TRUE(length->arguments(0).value().cast().type().has_string());
}

TEST(SubstraitPlanRewriterTest, castsMixedNotEqualArgumentsToString) {
  ::substrait::Plan plan;
  auto* notEqualExtension = plan.add_extensions()->mutable_extension_function();
  notEqualExtension->set_extension_uri_reference(uint32_t(-1));
  notEqualExtension->set_function_anchor(1);
  notEqualExtension->set_name("not_equal");

  auto* read =
      plan.add_relations()->mutable_root()->mutable_input()->mutable_read();
  auto* schema = read->mutable_base_schema();
  schema->add_names("CounterID");
  schema->mutable_struct_()->add_types()->CopyFrom(makeI32Type());

  auto* neq = read->mutable_filter()->mutable_scalar_function();
  neq->set_function_reference(1);
  neq->add_arguments()->mutable_value()->CopyFrom(makeFieldSelection(0));
  neq->add_arguments()->mutable_value()->CopyFrom(makeStringLiteral(""));

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  EXPECT_EQ("neq", findExtensionName(plan, neq->function_reference()));
  ASSERT_EQ(2, neq->arguments_size());
  EXPECT_TRUE(neq->arguments(0).value().has_cast());
  EXPECT_TRUE(neq->arguments(0).value().cast().type().has_string());
}

TEST(SubstraitPlanRewriterTest, materializesNestedGroupingScalarFunctions) {
  auto plan = decodePlan(kExtractGroupingPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_EQ(1, aggregate->groupings_size());
  ASSERT_EQ(3, aggregate->groupings(0).grouping_expressions_size());
  ASSERT_TRUE(aggregate->groupings(0).grouping_expressions(1).has_scalar_function());

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(aggregate->input().has_project());
  const auto& project = aggregate->input().project();
  ASSERT_GE(project.expressions_size(), 4);
  ASSERT_TRUE(project.expressions(3).has_scalar_function());
  EXPECT_EQ(
      "minute",
      findExtensionName(
          plan, project.expressions(3).scalar_function().function_reference()));
  EXPECT_NE(0, project.expressions(3).scalar_function().function_reference());
  EXPECT_EQ(
      "from_unixtime",
      findExtensionName(
          plan,
          project.expressions(3)
              .scalar_function()
              .arguments(0)
              .value()
              .scalar_function()
              .function_reference()));
  ASSERT_TRUE(
      project.expressions(3).scalar_function().arguments(0).value().has_scalar_function());
  EXPECT_NE(
      0,
      project.expressions(3)
          .scalar_function()
          .arguments(0)
          .value()
          .scalar_function()
          .function_reference());

  for (const auto& groupingExpr : aggregate->groupings(0).grouping_expressions()) {
    EXPECT_TRUE(groupingExpr.has_selection());
  }
}

TEST(SubstraitPlanRewriterTest, materializesArithmeticGroupingScalarFunctions) {
  auto plan = decodePlan(kArithmeticGroupingPlanBase64);
  auto* aggregate = findAggregate(
      plan.mutable_relations(0)->mutable_root()->mutable_input());
  ASSERT_TRUE(aggregate->input().has_project());
  const auto originalProjectExprCount = aggregate->input().project().expressions_size();
  ASSERT_EQ(4, aggregate->groupings(0).grouping_expressions_size());
  ASSERT_TRUE(aggregate->groupings(0).grouping_expressions(1).has_scalar_function());

  bytedance::bolt::tool::cli::substrait_rewrite::PlanRewriter::rewrite(plan);

  ASSERT_TRUE(aggregate->input().has_project());
  const auto& project = aggregate->input().project();
  ASSERT_GE(project.expressions_size(), originalProjectExprCount + 3);
  for (int index = 0; index < 3; ++index) {
    const auto& expression =
        project.expressions(originalProjectExprCount + index).scalar_function();
    EXPECT_EQ(
        "minus", findExtensionName(plan, expression.function_reference()));
    EXPECT_TRUE(expression.output_type().has_i64());
    ASSERT_EQ(2, expression.arguments_size());
    EXPECT_TRUE(expression.arguments(0).value().has_cast());
    EXPECT_TRUE(expression.arguments(1).value().has_cast());
    EXPECT_TRUE(expression.arguments(0).value().cast().type().has_i64());
    EXPECT_TRUE(expression.arguments(1).value().cast().type().has_i64());
  }

  for (const auto& groupingExpr : aggregate->groupings(0).grouping_expressions()) {
    EXPECT_TRUE(groupingExpr.has_selection());
  }
}

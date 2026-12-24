set(LLVM_LINK_COMPONENTS
  BitstreamReader
  FrontendOpenMP
  Support
  )

add_clang_library(clangTidyMalterlibModule STATIC
  ActorAnnotations.cpp
  ActorDispatchThisCheck.cpp
  ActorPhaseCheck.cpp
  AnnotationVerifier.cpp
  UseClassifier.cpp
  AsyncDestroyCheck.cpp
  CalledPointers.cpp
  CastAwayConstCheck.cpp
  CastAwayConstClassifier.cpp
  CheckedAccess.cpp
  ClosureBindings.cpp
  CoawaitPrecedenceCheck.cpp
  ConceptualPrefixCheck.cpp
  ContinueRunningOnActorCheck.cpp
  CoroutineActorReferenceCheck.cpp
  CoroutineLambdaCallCheck.cpp
  CoroutineReferenceCaptureCheck.cpp
  CoroutineReferenceParameterCheck.cpp
  CoroutineThreadLocalReferenceCheck.cpp
  CoroutineUnsafeThisCheck.cpp
  CoroutineUtils.cpp
  ExprEffects.cpp
  FixIts.cpp
  FlowContracts.cpp
  FlowEngine.cpp
  FlowEntry.cpp
  FlowIR.cpp
  FlowLowering.cpp
  FlowRules.cpp
  FlowSubset.cpp
  FlowCells.cpp
  FlowSolver.cpp
  FlowVerify.cpp
  FunctionNamingCheck.cpp
  HeaderDeclarationsOnlyCheck.cpp
  HeldData.cpp
  LibraryFunctions.cpp
  ListEffects.cpp
  LocalEntries.cpp
  LocalHolder.cpp
  MacroNamingCheck.cpp
  MalterlibCheck.cpp
  MalterlibOptions.cpp
  MalterlibTidyModule.cpp
  NamingUtils.cpp
  MemberOrderCheck.cpp
  NoZeroBitScanCheck.cpp
  OriginFlow.cpp
  ParameterNamingCheck.cpp
  ParameterOwnershipCheck.cpp
  RunsToCompletion.cpp
  RunsToCompletionCheck.cpp
  StackSegments.cpp
  StorageModel.cpp
  StructNotClassCheck.cpp
  ThreadLocalStorageCheck.cpp
  ThreadLocalUtils.cpp
  TypeSummary.cpp
  TypeSummaryDebug.cpp
  TypeNamingCheck.cpp
  UnusedParameterCastCheck.cpp
  ValueFlow.cpp
  VariableNamingCheck.cpp
  WorkBudget.cpp
  EndReads.cpp
  WrittenCode.cpp

  LINK_LIBS
  clangTidy
  clangTidyUtils

  DEPENDS
  omp_gen
  ClangDriverOptions
  )

# Declares the context functions for X/Open itself (StackSegments.cpp).
set_source_files_properties(StackSegments.cpp PROPERTIES
  SKIP_PRECOMPILE_HEADERS ON)

clang_target_link_libraries(clangTidyMalterlibModule
  PRIVATE
  clangAST
  clangASTMatchers
  clangAnalysis
  clangBasic
  clangLex
  clangSema
  clangSerialization
  )
add_subdirectory(plugin)
